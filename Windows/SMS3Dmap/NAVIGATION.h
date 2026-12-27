#pragma once
#include "world_data.h"
//#include "test.h"
#include <vector>
#include <queue>
#include <unordered_map>
#include <unordered_set>
#include <tuple>
#include <limits>
#include <bit>
#include <memory>
#include <atomic>
#include <shared_mutex>
#include <cmath>
#include <algorithm>

// 高性能基于格子的双向 A* 路径查找（头文件内实现，对外接口与原版完全兼容）
// 核心优化：
//   1. NavChunk 128位列掩码预计算：将“可站立性”“3格起跳/下落净空”“最高遮挡高度”压缩到位掩码，
//      且利用“同一列内任意两个可站立格高度差 >= 3”的性质，单次位运算即可定位 [-1, +1] 唯一落脚高度。
//   2. NavWorldCache + read_solid_columns：懒加载全局缓存，直接从内存缓存或磁盘 RLE 解码到位掩码，
//      避免对 chunks() 的百万次加锁/解压及渲染缓存淘汰；配合 on_chunk_write 回调实时失效更新。
//   3. FastGrid 256槽直接映射缓存 + 区块内部快速路径：单次搜索内几乎零锁、零哈希冲突。
//   4. 精确双向 A* + 一致势能（Consistent Potential）+ 紧致三维启发函数：
//      彻底消除高落差（如 1F<->5F）与避雨模式下的单向搜索膨胀与方向不对称，保证与原代价定义严格一致的最优解。
//   5. 区域导航（NavigateToArea / NavigateTo(Location)）：以区域盒内全部可站立格为多源 0 代价反向种子，
//      前向改用“到区域盒”的紧致距离（逐点一致启发的 min，仍一致）导向，
//      路径终点为区域内实际代价最小的可达可站立格；种子超过 kMaxAreaSeeds 时等距抽样以控制开销。
//      导航统一以 Location 为目标（NavigateTo(Location) 为统一入口，按 effective_area() 分发）；
//      原 NavigateTo(ivec3) 保留为兼容接口，内部临时构建单点 Location 后复用统一入口。

namespace Navigation {

// ============================================================
//  §1  NavChunk：单个 16x128x16 区块的列位掩码预计算
// ============================================================
struct NavChunk {
    // 下标 idx = (lx << 4) | lz，每列用两个 uint64_t 表示 local_y = 0..63 与 64..127
    uint64_t solid_lo[256]{};  // 非空气方块掩码 (y=0..63)
    uint64_t solid_hi[256]{};  // 非空气方块掩码 (y=64..127)
    uint64_t stand_lo[256]{};  // 可站立且头顶2格净空：solid[y-1] & air[y] & air[y+1]
    uint64_t stand_hi[256]{};
    uint64_t clr3_lo[256]{};   // 连续3格空气净空：air[y] & air[y+1] & air[y+2]
    uint64_t clr3_hi[256]{};
    int16_t  top_solid[256]{}; // 该列最高非空气方块的 local_y（全空则为 -1）
    uint64_t unwalk_lo[256]{}; // 不可行走方块掩码 (y=0..63)
    uint64_t unwalk_hi[256]{}; // 不可行走方块掩码 (y=64..127)

    // 非默认权重方块：按 (层 y, 权重类) 压缩成 256 位列掩码，通常每个区块只有几条
    struct WeightRun {
        uint8_t  ly;
        uint8_t  cls;
        uint64_t mask[4];
    };
    std::vector<WeightRun> weight_runs;

    // 根据已填充的 solid_lo/solid_hi 计算派生位掩码
    void finalize_masks() {
        for (int idx = 0; idx < 256; ++idx) {
            const uint64_t slo = solid_lo[idx];
            const uint64_t shi = solid_hi[idx];

            if      (shi) top_solid[idx] = int16_t(127 - std::countl_zero(shi));
            else if (slo) top_solid[idx] = int16_t(63  - std::countl_zero(slo));
            else          top_solid[idx] = -1;

            // 注意：world_data.h 中 y < -Ydelta 与 y > max_Y 均返回空气，
            // 因此 y=-1 视为空气（非实体，slo<<1 最低位为 0），y=128,129 视为空气（移位高位补 1）
            const uint64_t alo     = ~slo;
            const uint64_t ahi     = ~shi;
            const uint64_t slo_sh1 = (slo << 1);
            const uint64_t shi_sh1 = (shi << 1) | (slo >> 63);
            const uint64_t alo_sr1 = (alo >> 1) | (ahi << 63);
            const uint64_t ahi_sr1 = (ahi >> 1) | (1ULL << 63);

            // 站在不可行走方块（水、树叶）上不合法：把这类支撑位从可站立掩码中剔除
            const uint64_t uw_sh1_lo = unwalk_lo[idx] << 1;
            const uint64_t uw_sh1_hi = (unwalk_hi[idx] << 1) | (unwalk_lo[idx] >> 63);
            stand_lo[idx] = slo_sh1 & alo & alo_sr1 & ~uw_sh1_lo;
            stand_hi[idx] = shi_sh1 & ahi & ahi_sr1 & ~uw_sh1_hi;

            const uint64_t alo_sr2 = (alo >> 2) | (ahi << 62);
            const uint64_t ahi_sr2 = (ahi >> 2) | (3ULL << 62);

            clr3_lo[idx] = alo & alo_sr1 & alo_sr2;
            clr3_hi[idx] = ahi & ahi_sr1 & ahi_sr2;
        }
    }

    void build_from_chunk(const Chunk& ck) {
        weight_runs.clear();
        // (层 y << 8 | 权重类) -> 256 位列掩码
        std::unordered_map<uint32_t, std::array<uint64_t, 4>> weight_map;
        for (int x = 0; x < 16; ++x) {
            for (int z = 0; z < 16; ++z) {
                const int idx = (x << 4) | z;
                uint64_t slo = 0, shi = 0, ulo = 0, uhi = 0;
                for (int y = 0; y < 128; ++y) {
                    const BlockType bt = ck[x][y][z].type;
                    if (bt == BlockType::air) continue;
                    if (y < 64) slo |= (1ULL << y); else shi |= (1ULL << (y - 64));
                    if (nav_is_unwalkable(bt)) {
                        if (y < 64) ulo |= (1ULL << y); else uhi |= (1ULL << (y - 64));
                    }
                    const uint8_t cls = nav_weight_class_of(bt);
                    if (cls) weight_map[(uint32_t(y) << 8) | cls][idx >> 6] |= (1ULL << (idx & 63));
                }
                solid_lo[idx] = slo;
                solid_hi[idx] = shi;
                unwalk_lo[idx] = ulo;
                unwalk_hi[idx] = uhi;
            }
        }
        for (const auto& kv : weight_map) {
            WeightRun r{};
            r.ly  = uint8_t(kv.first >> 8);
            r.cls = uint8_t(kv.first & 0xFF);
            r.mask[0] = kv.second[0];
            r.mask[1] = kv.second[1];
            r.mask[2] = kv.second[2];
            r.mask[3] = kv.second[3];
            weight_runs.push_back(r);
        }
        finalize_masks();
    }

    // 站在 support_ly 层方块上的附加代价（默认权重 1 时返回 0，不改变原有代价）
    inline float weight_extra(int idx, int support_ly) const {
        if (support_ly < 0 || support_ly > 127) return 0.0f;
        for (const auto& r : weight_runs) {
            if (int(r.ly) != support_ly) continue;
            if ((r.mask[idx >> 6] >> (idx & 63)) & 1ULL)
                return nav_weight_palette[r.cls] - 1.0f;
        }
        return 0.0f;
    }

    // 该格下方方块是否不可行走（用于掩码未覆盖的边界情况）
    inline bool support_unwalkable(int idx, int support_ly) const {
        if (unsigned(support_ly) > 127u) return false;
        return (support_ly < 64) ? bool((unwalk_lo[idx] >> support_ly) & 1ULL)
                                 : bool((unwalk_hi[idx] >> (support_ly - 64)) & 1ULL);
    }

    // 查询 (idx, ly) 是否可站立（0 <= ly <= 127）
    inline bool is_standable_idx(int idx, int ly) const {
        if (unsigned(ly) > 127u) return false;
        return (ly < 64) ? bool((stand_lo[idx] >> ly) & 1ULL)
                         : bool((stand_hi[idx] >> (ly - 64)) & 1ULL);
    }

    // 一次性提取列 idx 在 [center_ly - 1, center_ly + 1] 的 3 位可站立掩码（bit0=-1, bit1=0, bit2=+1）
    // 由于可站立要求下方实体且自身及上方1格为空气，同一列内任意两个可站立高度差 >= 3，
    // 因此返回值只可能是 0, 1, 2, 4 之一（至多 1 位为 1）！
    inline uint32_t stand_window3(int idx, int center_ly) const {
        const int b = center_ly - 1; // 对于合法站立格 1..127，b 位于 0..126
        if (unsigned(b) < 62u)  return uint32_t(stand_lo[idx] >> b) & 7u;
        if (unsigned(b) >= 64u) return (b <= 126) ? (uint32_t(stand_hi[idx] >> (b - 64)) & 7u) : 0u;
        if (b >= 62)            return uint32_t((stand_lo[idx] >> b) | (stand_hi[idx] << (64 - b))) & 7u;
        return 0u;
    }

    // 查询 (idx, ly) 向上连续 3 格是否均为空气（0 <= ly <= 127）
    inline bool has_clr3_idx(int idx, int ly) const {
        if (unsigned(ly) > 127u) return false;
        return (ly < 64) ? bool((clr3_lo[idx] >> ly) & 1ULL)
                         : bool((clr3_hi[idx] >> (ly - 64)) & 1ULL);
    }

    // 返回列 idx 在 >= ly 处的最低非空气方块 local_y（若上方全空则返回 -1）
    inline int lowest_solid_at_or_above(int idx, int ly) const {
        if (ly < 64) {
            uint64_t m = solid_lo[idx] >> ly;
            if (m) return ly + std::countr_zero(m);
            if (solid_hi[idx]) return 64 + std::countr_zero(solid_hi[idx]);
            return -1;
        }
        uint64_t m = solid_hi[idx] >> (ly - 64);
        if (m) return ly + std::countr_zero(m);
        return -1;
    }
};

// ============================================================
//  §2  NavWorldCache：线程安全全局懒加载区块缓存
//      使用 shared_ptr<const NavChunk> 保证并发搜索与方块编辑失效时绝对安全（无悬垂指针）。
// ============================================================
class NavWorldCache {
    std::unordered_map<uint64_t, std::shared_ptr<const NavChunk>> cache_;
    mutable std::shared_mutex                                     mtx_;
    std::atomic<uint64_t>                                         write_epoch_{ 0 };

    static inline uint64_t pack_chunk(int cx, int cz) {
        return (uint64_t(uint32_t(cx)) << 32) | uint32_t(cz);
    }
public:
    std::shared_ptr<const NavChunk> get(int cx, int cz) {
        const uint64_t k = pack_chunk(cx, cz);
        {
            std::shared_lock<std::shared_mutex> rl(mtx_);
            auto it = cache_.find(k);
            if (it != cache_.end()) return it->second;
        }
        const uint64_t epoch_before = write_epoch_.load(std::memory_order_acquire);
        auto built = std::make_shared<NavChunk>();
        // 复用 chunks_struct 已有的整块读取接口（一次加锁返回整个区块），
        // 再一次性预处理，避免逐方块调用 chunks(...)
        const auto snapshot=chunks.snapshot_chunk(ivec2{ cx, cz });
        built->build_from_chunk(*snapshot);

        std::unique_lock<std::shared_mutex> wl(mtx_);
        auto it = cache_.find(k);
        if (it != cache_.end()) return it->second;
        if (write_epoch_.load(std::memory_order_relaxed) == epoch_before) {
            cache_.emplace(k, built);
        }
        return built;
    }

    void invalidate(int cx, int cz) {
        const uint64_t k = pack_chunk(cx, cz);
        std::unique_lock<std::shared_mutex> wl(mtx_);
        write_epoch_.fetch_add(1, std::memory_order_release);
        cache_.erase(k);
    }

    void clear() {
        std::unique_lock<std::shared_mutex> wl(mtx_);
        write_epoch_.fetch_add(1, std::memory_order_release);
        cache_.clear();
    }
};

inline NavWorldCache g_nav_cache;

struct NavCacheHookRegistrar {
    NavCacheHookRegistrar() {
        chunks.on_chunk_write = [](ivec2 c) {
            g_nav_cache.invalidate(c.x, c.z);
        };
    }
};
inline NavCacheHookRegistrar g_nav_cache_hook_registrar;

// ============================================================
//  §3  坐标压缩/解压与开放寻址哈希表 FlatIndexMap
// ============================================================
static inline uint64_t nav_pack_pos(int x, int y, int z) {
    return (uint64_t(uint32_t(x) & 0x0FFFFFFFu) << 36) |
           (uint64_t(uint32_t(z) & 0x0FFFFFFFu) << 8)  |
           uint64_t(uint8_t(y + Ydelta));
}
static inline ivec3 nav_unpack_pos(uint64_t k) {
    int32_t x = int32_t(uint32_t((k >> 36) & 0x0FFFFFFFu) << 4) >> 4;
    int32_t z = int32_t(uint32_t((k >>  8) & 0x0FFFFFFFu) << 4) >> 4;
    int     y = int(k & 0xFFu) - Ydelta;
    return { x, y, z };
}

struct FlatIndexMap {
    std::vector<uint64_t> keys;
    std::vector<uint32_t> vals;
    uint32_t mask  = 0;
    uint32_t count = 0;

    void init(uint32_t cap_pow2 = 32768) {
        keys.assign(cap_pow2, UINT64_MAX);
        vals.assign(cap_pow2, UINT32_MAX);
        mask  = cap_pow2 - 1;
        count = 0;
    }
    static inline uint32_t hash64(uint64_t k) {
        k ^= k >> 33;
        k *= 0xff51afd7ed558ccdULL;
        k ^= k >> 33;
        return uint32_t(k);
    }
    void rehash() {
        uint32_t new_cap = uint32_t(keys.size()) * 2;
        std::vector<uint64_t> nk(new_cap, UINT64_MAX);
        std::vector<uint32_t> nv(new_cap, UINT32_MAX);
        uint32_t nm = new_cap - 1;
        for (size_t i = 0; i < keys.size(); ++i) {
            if (keys[i] != UINT64_MAX) {
                uint32_t pos = hash64(keys[i]) & nm;
                while (nk[pos] != UINT64_MAX) pos = (pos + 1) & nm;
                nk[pos] = keys[i];
                nv[pos] = vals[i];
            }
        }
        keys.swap(nk);
        vals.swap(nv);
        mask = nm;
    }
    inline uint32_t find(uint64_t k) const {
        uint32_t pos = hash64(k) & mask;
        while (keys[pos] != UINT64_MAX) {
            if (keys[pos] == k) return vals[pos];
            pos = (pos + 1) & mask;
        }
        return UINT32_MAX;
    }
    inline uint32_t insert_new(uint64_t k, uint32_t new_val) {
        if ((count + 1) * 10 >= uint32_t(keys.size()) * 7) rehash();
        uint32_t pos = hash64(k) & mask;
        while (keys[pos] != UINT64_MAX) {
            if (keys[pos] == k) return vals[pos];
            pos = (pos + 1) & mask;
        }
        keys[pos] = k;
        vals[pos] = new_val;
        count++;
        return new_val;
    }
};

// ============================================================
//  §4  FastGrid：单次搜索局部 256 槽直接映射缓存（L1 友好，生命周期自动持有）
// ============================================================
struct FastGrid {
    struct Slot {
        int             cx = INT_MAX;
        int             cz = INT_MAX;
        const NavChunk* ck = nullptr;
    };
    Slot slots[256]{};
    std::vector<std::shared_ptr<const NavChunk>> pinned;

    FastGrid() { pinned.reserve(128); }

    inline const NavChunk* get_chunk(int cx, int cz) {
        const uint32_t h = ((uint32_t(cx) * 0x9E3779B1u) ^ (uint32_t(cz) * 0x85EBCA77u)) & 255u;
        Slot& s = slots[h];
        if (s.cx == cx && s.cz == cz) return s.ck;
        auto sp = g_nav_cache.get(cx, cz);
        const NavChunk* raw = sp.get();
        pinned.push_back(std::move(sp));
        s.cx = cx;
        s.cz = cz;
        s.ck = raw;
        return raw;
    }

    inline bool is_standable_ly(int x, int ly, int z) {
        return get_chunk(x >> 4, z >> 4)->is_standable_idx(((x & 15) << 4) | (z & 15), ly);
    }

    // 避雨模式露天权重计算（与 world_data.h 中 chunks_struct::get_open_air_weight 保持严格一致）
    inline int get_open_air_weight(int x, int y, int z,
                                   int base_dest_weight, const vec3& player_pos) {
        int basic_weight = 1;
        switch (stage.settings.huge_open_air_weight) {
        case 0: basic_weight = 1; break;
        case 1: basic_weight = 20; break;
        case 2: {
            if (!stage.world.navigating) { basic_weight = 1; break; }
            float dp = Distance(vec3(float(x), float(y), float(z)) - player_pos);
            int w_near = clamp<int>(linear_map(dp, 30, 60, 20, 1), 1, 20);
            basic_weight = max(base_dest_weight, w_near);
            break;
        }
        }
        const int ly  = y + Ydelta;
        const int cx  = x >> 4, cz = z >> 4;
        const int idx = ((x & 15) << 4) | (z & 15);
        const NavChunk* ck = get_chunk(cx, cz);

        if (ly > ck->top_solid[idx]) return basic_weight * 20;

        const int h_idx   = ck->lowest_solid_at_or_above(idx, ly);
        const int h_world = (h_idx >= 0) ? (h_idx - Ydelta) : (128 - Ydelta);

        int weight = 0;
        for (int dx = -1; dx <= 1; ++dx) {
            for (int dz = -1; dz <= 1; ++dz) {
                if (dx == 0 && dz == 0) continue;
                const int nx = x + dx, nz = z + dz;
                const NavChunk* nck = ((nx >> 4) == cx && (nz >> 4) == cz)
                                      ? ck
                                      : get_chunk(nx >> 4, nz >> 4);
                const int16_t top = nck->top_solid[((nx & 15) << 4) | (nz & 15)];
                if (top < 0 || top + 1 < h_world) {
                    weight += (dx * dz ? 1 : 2) * basic_weight;
                }
            }
        }
        return weight;
    }
};

// ============================================================
//  §5  公开 API（与原版签名及语义完全兼容）
// ============================================================
using Path = std::vector<ivec3>;

// 判断格子是否“可站立”：要求当前格子为空气，且下方格子非空气
inline bool is_walkable(const ivec3& p) {
    auto b = chunks(p.x, p.y, p.z);
    if (b.type != BlockType::air) return false;
    auto below = chunks(p.x, p.y - 1, p.z);
    return (below.type != BlockType::air) && !nav_is_unwalkable(below.type);
}

// 当前格子和上方一格均为空气，且下方不是空气（头顶至少 2 格空间）
inline bool IsStandableWithHeadroom(const ivec3& p) {
    const int ly = p.y + Ydelta;
    if (ly < 0 || ly > 127) {
        auto cur = chunks(p.x, p.y, p.z);
        if (cur.type != BlockType::air) return false;
        auto above = chunks(p.x, p.y + 1, p.z);
        if (above.type != BlockType::air) return false;
        auto below = chunks(p.x, p.y - 1, p.z);
        return (below.type != BlockType::air) && !nav_is_unwalkable(below.type);
    }
    const auto ck = g_nav_cache.get(p.x >> 4, p.z >> 4);
    return ck->is_standable_idx(((p.x & 15) << 4) | (p.z & 15), ly);
}

// 规范化目标点：修正 y 到合法区间并向下寻找最高可站立位置（O(1) 位掩码查找）
inline bool SanitizeDestination(ivec3& p) {
    const int minY = -Ydelta;
    const int maxY = 128 - Ydelta - 1;
    if (p.y < minY) p.y = minY;
    if (p.y > maxY) p.y = maxY;

    const auto ck = g_nav_cache.get(p.x >> 4, p.z >> 4);
    const int ly  = p.y + Ydelta; // 0..127
    const int idx = ((p.x & 15) << 4) | (p.z & 15);

    if (ly >= 64) {
        const int hi_bit = ly - 64;
        const uint64_t mask_hi = (hi_bit == 63) ? ~0ULL : ((1ULL << (hi_bit + 1)) - 1ULL);
        const uint64_t m_hi = ck->stand_hi[idx] & mask_hi;
        if (m_hi) {
            p.y = (127 - std::countl_zero(m_hi)) - Ydelta;
            return true;
        }
        const uint64_t m_lo = ck->stand_lo[idx];
        if (m_lo) {
            p.y = (63 - std::countl_zero(m_lo)) - Ydelta;
            return true;
        }
    } else {
        const uint64_t mask_lo = (ly == 63) ? ~0ULL : ((1ULL << (ly + 1)) - 1ULL);
        const uint64_t m_lo = ck->stand_lo[idx] & mask_lo;
        if (m_lo) {
            p.y = (63 - std::countl_zero(m_lo)) - Ydelta;
            return true;
        }
    }
    p.y = minY - 1;
    return false;
}

namespace detail {

// 紧致且一致（consistent）的三维启发函数：
// 每步最多同时在水平移动 1（或对角线 sqrt(2)）且竖直移动 1（额外 +5 代价），
// 故真实下界为 max(horiz, |dy|) + 5*|dy|，大幅改善高落差（跨多层楼）时的搜索导向。
inline float nav_h_tight(const ivec3& a, const ivec3& b, bool allow_diag) {
    const int dx = std::abs(a.x - b.x);
    const int dz = std::abs(a.z - b.z);
    const float horiz = allow_diag
        ? (float(std::max(dx, dz)) + 0.41421356f * float(std::min(dx, dz)))
        : float(dx + dz);
    const float dy = float(std::abs(a.y - b.y));
    return std::max(horiz, dy) + 5.0f * dy;
}

// 到轴对齐区域盒 [lo, hi] 的紧致距离：等价于对盒内每格取 nav_h_tight 的 min，
// 一致启发的 min 仍一致，因此可直接替换单点启发用于一致势能双向 A*。
inline float nav_h_box(const ivec3& p, const ivec3& lo, const ivec3& hi, bool allow_diag) {
    const int dx = std::max(std::max(lo.x - p.x, 0), p.x - hi.x);
    const int dz = std::max(std::max(lo.z - p.z, 0), p.z - hi.z);
    const float horiz = allow_diag
        ? (float(std::max(dx, dz)) + 0.41421356f * float(std::min(dx, dz)))
        : float(dx + dz);
    const float dy = float(std::max(std::max(lo.y - p.y, 0), p.y - hi.y));
    return std::max(horiz, dy) + 5.0f * dy;
}

// 双向 A* 核心：backward_seeds 为反向搜索的 0 代价种子（单点恰 1 个，区域为多源），
// h2target(p) 为 p 到目标集合的紧致一致启发（单点：nav_h_tight(p,t)；区域：nav_h_box(p,lo,hi)）。
// 势能满足 potB == -potF，折算边权非负，topF + topB >= bestCost 时精确最优停止。
template <class H2Target>
Path nav_bidir_core(const ivec3& s, H2Target h2target,
                    const std::vector<uint64_t>& backward_seeds,
                    bool allow_diag, int maxNodes) {
    Path outPath;

    FastGrid grid;
    const bool rain_mode  = (stage.settings.navigation_mode == 1);
    const vec3 player_pos = player.position;
    const int base_dest_weight = (rain_mode && stage.world.navigating)
        ? clamp<int>(linear_map(Distance(stage.world.destination.center() - ivec3(player_pos)), 100, 200, 20, 1), 1, 20)
        : 1;

    static constexpr int dirs[8][2] = {
        { 1, 0}, {-1, 0}, { 0, 1}, { 0,-1},
        { 1, 1}, { 1,-1}, {-1, 1}, {-1,-1}
    };
    const int dir_count = allow_diag ? 8 : 4;
    const float sqrt2 = std::sqrt(2.0f);

    // 双向一致势能函数：仅把原单点版本的“到 t 的距离”换成“到目标集合的距离”
    auto potF = [&](const ivec3& p) -> float {
        return 0.5f * (h2target(p) - nav_h_tight(s, p, allow_diag));
    };
    auto potB = [&](const ivec3& p) -> float {
        return 0.5f * (nav_h_tight(s, p, allow_diag) - h2target(p));
    };

    // flags: 0x1=inOpenF, 0x2=closedF, 0x4=inOpenB, 0x8=closedB
    struct BiNode {
        uint64_t key;
        float    gF, gB;
        uint32_t parentF, parentB;
        uint8_t  flags;
    };
    std::vector<BiNode> nodes;
    nodes.reserve(16384);
    FlatIndexMap idx_map;
    idx_map.init(32768);

    struct PQ { float f; float g; uint32_t id; };
    auto cmp = [](const PQ& a, const PQ& b) {
        if (a.f != b.f) return a.f > b.f; // 最小 f 优先
        return a.g < b.g;                 // 相同 f 时更大 g 优先（加速前沿汇合）
    };
    std::priority_queue<PQ, std::vector<PQ>, decltype(cmp)> openF(cmp), openB(cmp);

    const uint64_t sk = nav_pack_pos(s.x, s.y, s.z);
    idx_map.insert_new(sk, 0);
    nodes.push_back({ sk, 0.0f, INFINITY, UINT32_MAX, UINT32_MAX, 0x1 });
    openF.push({ potF(s), 0.0f, 0 });

    // 反向多源种子：g = 0、无 parent，前向前沿触及任意种子即自然汇合
    for (const uint64_t seed_key : backward_seeds) {
        if (seed_key == sk) continue;
        const uint32_t id = uint32_t(nodes.size());
        idx_map.insert_new(seed_key, id);
        nodes.push_back({ seed_key, INFINITY, 0.0f, UINT32_MAX, UINT32_MAX, 0x4 });
        openB.push({ potB(nav_unpack_pos(seed_key)), 0.0f, id });
    }
    if (openB.empty()) return outPath;

    float    bestCost = INFINITY;
    uint32_t meetId   = UINT32_MAX;
    int      nodesCnt = 0;

    auto clean_top = [&](auto& pq, uint8_t closed_bit) {
        while (!pq.empty() && (nodes[pq.top().id].flags & closed_bit))
            pq.pop();
    };

    while (nodesCnt < maxNodes) {
        clean_top(openF, 0x2);
        clean_top(openB, 0x8);
        if (openF.empty() || openB.empty()) break;

        const float topF = openF.top().f;
        const float topB = openB.top().f;
        if (topF + topB >= bestCost - 1e-4f) break;

        // 总是扩展规模较小一侧的优先队列，使双向搜索树均衡且对孤立点极速剪枝
        if (openF.size() <= openB.size()) {
            // ---------------- 前向扩展 ----------------
            const uint32_t cid = openF.top().id;
            openF.pop();
            nodes[cid].flags |= 0x2;
            nodesCnt++;

            const ivec3 ck    = nav_unpack_pos(nodes[cid].key);
            const int   ck_ly = ck.y + Ydelta;
            const float gcur  = nodes[cid].gF;

            if (nodes[cid].flags & 0x4) {
                const float total = gcur + nodes[cid].gB;
                if (total < bestCost) { bestCost = total; meetId = cid; }
            }

            const int lx = ck.x & 15, lz = ck.z & 15;
            const NavChunk* center_ck = grid.get_chunk(ck.x >> 4, ck.z >> 4);
            const bool interior = (unsigned(lx - 1) < 14u) && (unsigned(lz - 1) < 14u);
            const bool ck_clr3  = center_ck->has_clr3_idx((lx << 4) | lz, ck_ly);

            for (int di = 0; di < dir_count; ++di) {
                const int dx = dirs[di][0], dz = dirs[di][1];
                const bool diag = (di >= 4);
                const int nx = ck.x + dx, nz = ck.z + dz;
                const int n_idx = ((nx & 15) << 4) | (nz & 15);
                const NavChunk* nb_ck = interior ? center_ck : grid.get_chunk(nx >> 4, nz >> 4);

                const uint32_t m = nb_ck->stand_window3(n_idx, ck_ly);
                if (!m) continue;

                const int dy    = int(m == 4) - int(m == 1);
                const int ny_ly = ck_ly + dy;
                if (ny_ly > 125) continue; // 与原版 nb.y + 2 < 128 - Ydelta 一致

                if (diag) {
                    if (interior) {
                        if (!center_ck->is_standable_idx(((nx & 15) << 4) | lz, ny_ly) ||
                            !center_ck->is_standable_idx((lx << 4) | (nz & 15), ny_ly)) continue;
                    } else {
                        if (!grid.is_standable_ly(nx, ny_ly, ck.z) ||
                            !grid.is_standable_ly(ck.x, ny_ly, nz)) continue;
                    }
                }
                if (dy > 0 && !ck_clr3) continue;
                if (dy < 0 && !nb_ck->has_clr3_idx(n_idx, ny_ly)) continue;

                const int ny = ny_ly - Ydelta;
                const uint64_t nk  = nav_pack_pos(nx, ny, nz);
                uint32_t       nid = idx_map.find(nk);
                if (nid != UINT32_MAX && (nodes[nid].flags & 0x2)) continue;

                float moveCost = (diag ? sqrt2 : 1.0f) + (dy != 0 ? 5.0f : 0.0f);
                if (rain_mode) {
                    moveCost *= float(grid.get_open_air_weight(nx, ny, nz, base_dest_weight, player_pos) + 1);
                }
                // 方块权重：站在 (nx, ny-1, nz) 方块上的附加代价（默认权重 1 → 0）
                moveCost += nb_ck->weight_extra(n_idx, ny_ly - 1);
                const float tg = gcur + moveCost;

                if (nid == UINT32_MAX) {
                    nid = uint32_t(nodes.size());
                    idx_map.insert_new(nk, nid);
                    nodes.push_back({ nk, tg, INFINITY, cid, UINT32_MAX, 0x1 });
                } else {
                    if ((nodes[nid].flags & 0x1) && tg >= nodes[nid].gF) continue;
                    nodes[nid].gF      = tg;
                    nodes[nid].parentF = cid;
                    nodes[nid].flags  |= 0x1;
                    if (nodes[nid].flags & 0x4) {
                        const float total = tg + nodes[nid].gB;
                        if (total < bestCost) { bestCost = total; meetId = nid; }
                    }
                }
                openF.push({ tg + potF({ nx, ny, nz }), tg, nid });
            }
        } else {
            // ---------------- 反向扩展（枚举前向有向边 u -> ck） ----------------
            const uint32_t cid = openB.top().id;
            openB.pop();
            nodes[cid].flags |= 0x8;
            nodesCnt++;

            const ivec3 ck    = nav_unpack_pos(nodes[cid].key);
            const int   ck_ly = ck.y + Ydelta;
            const float gcur  = nodes[cid].gB;

            if (nodes[cid].flags & 0x1) {
                const float total = nodes[cid].gF + gcur;
                if (total < bestCost) { bestCost = total; meetId = cid; }
            }

            if (ck_ly > 125) continue; // 前向边不会进入 ly > 125 的节点

            const int lx = ck.x & 15, lz = ck.z & 15;
            const NavChunk* center_ck = grid.get_chunk(ck.x >> 4, ck.z >> 4);
            const bool interior = (unsigned(lx - 1) < 14u) && (unsigned(lz - 1) < 14u);
            const bool ck_clr3  = center_ck->has_clr3_idx((lx << 4) | lz, ck_ly);
            const float dest_w  = rain_mode
                ? float(grid.get_open_air_weight(ck.x, ck.y, ck.z, base_dest_weight, player_pos) + 1)
                : 1.0f;

            for (int di = 0; di < dir_count; ++di) {
                const int dx = dirs[di][0], dz = dirs[di][1];
                const bool diag = (di >= 4);
                const int ux = ck.x + dx, uz = ck.z + dz;

                // 前向对角移动 u -> ck 的侧向墙角检查高度为目标格 ck.y
                if (diag) {
                    if (interior) {
                        if (!center_ck->is_standable_idx((lx << 4) | (uz & 15), ck_ly) ||
                            !center_ck->is_standable_idx(((ux & 15) << 4) | lz, ck_ly)) continue;
                    } else {
                        if (!grid.is_standable_ly(ck.x, ck_ly, uz) ||
                            !grid.is_standable_ly(ux, ck_ly, ck.z)) continue;
                    }
                }

                const int u_idx = ((ux & 15) << 4) | (uz & 15);
                const NavChunk* u_ck = interior ? center_ck : grid.get_chunk(ux >> 4, uz >> 4);
                const uint32_t m = u_ck->stand_window3(u_idx, ck_ly);
                if (!m) continue;

                const int u_delta = int(m == 4) - int(m == 1);
                const int u_ly    = ck_ly + u_delta;
                const int fwd_dy  = -u_delta; // ck.y - uy

                if (fwd_dy > 0 && !u_ck->has_clr3_idx(u_idx, u_ly)) continue;
                if (fwd_dy < 0 && !ck_clr3) continue;

                const int uy = u_ly - Ydelta;
                const uint64_t uk  = nav_pack_pos(ux, uy, uz);
                uint32_t       uid = idx_map.find(uk);
                if (uid != UINT32_MAX && (nodes[uid].flags & 0x8)) continue;

                float moveCost = ((diag ? sqrt2 : 1.0f) + (fwd_dy != 0 ? 5.0f : 0.0f)) * dest_w;
                // 反向扩展：u -> ck，站在 ck 下方方块上的附加代价
                moveCost += center_ck->weight_extra(((ck.x & 15) << 4) | (ck.z & 15), ck_ly - 1);
                const float tg       = gcur + moveCost;

                if (uid == UINT32_MAX) {
                    uid = uint32_t(nodes.size());
                    idx_map.insert_new(uk, uid);
                    nodes.push_back({ uk, INFINITY, tg, UINT32_MAX, cid, 0x4 });
                } else {
                    if ((nodes[uid].flags & 0x4) && tg >= nodes[uid].gB) continue;
                    nodes[uid].gB      = tg;
                    nodes[uid].parentB = cid;
                    nodes[uid].flags  |= 0x4;
                    if (nodes[uid].flags & 0x1) {
                        const float total = nodes[uid].gF + tg;
                        if (total < bestCost) { bestCost = total; meetId = uid; }
                    }
                }
                openB.push({ tg + potB({ ux, uy, uz }), tg, uid });
            }
        }
    }

    if (meetId != UINT32_MAX) {
        std::vector<ivec3> fpart;
        for (uint32_t p = meetId; p != UINT32_MAX; p = nodes[p].parentF)
            fpart.push_back(nav_unpack_pos(nodes[p].key));
        outPath.assign(fpart.rbegin(), fpart.rend());
        for (uint32_t p = nodes[meetId].parentB; p != UINT32_MAX; p = nodes[p].parentB)
            outPath.push_back(nav_unpack_pos(nodes[p].key));
    }
    return outPath;
}

} // namespace detail

// 区域反向种子上限：超过时等距抽样，保证超大区域的种子开销可控（终点仍在区域内）
inline constexpr size_t kMaxAreaSeeds = 32768;

// 从 player.position 导航到区域 [lo, hi]（任意对角顺序均可，内部规范化），
// 返回路径（包含首尾；区域内无可站立格或不可达时返回空向量）。
// 路径终点为区域内实际代价最小的可达可站立格，而非区域中点。
inline Path NavigateToArea(ivec3 lo, ivec3 hi, int maxNodes = 200000) {
    Path outPath;

    for (int c = 0; c < 3; ++c)
        if (lo[c] > hi[c]) std::swap(lo[c], hi[c]);

    // y 裁剪到可寻址高度（x/z 由位打包截断天然安全）
    const int minY = -Ydelta;
    const int maxY = 128 - Ydelta - 1;
    lo.y = std::max(lo.y, minY);
    hi.y = std::min(hi.y, maxY);
    if (lo.y > hi.y) {
        std::cerr << "NavigateToArea: area has no legal y range after clamping\n";
        return outPath;
    }

    ivec3 s(int(std::floor(player.x)), int(std::floor(player.y)), int(std::floor(player.z)));
    if (!SanitizeDestination(s)) {
        std::cerr << "NavigateToArea: start cannot be sanitized: "
                  << s.x << "," << s.y << "," << s.z << "\n";
        return outPath;
    }
    if (s.x >= lo.x && s.x <= hi.x && s.y >= lo.y && s.y <= hi.y &&
        s.z >= lo.z && s.z <= hi.z) {
        outPath.push_back(s); // 起点已在区域内
        return outPath;
    }

    // 按区块批量枚举盒内全部可站立格作为反向种子（列内用位运算截取 y 区间）
    std::vector<uint64_t> seeds;
    const int ly_lo = lo.y + Ydelta; // 0..127
    const int ly_hi = hi.y + Ydelta;
    const int cx0 = lo.x >> 4, cx1 = hi.x >> 4;
    const int cz0 = lo.z >> 4, cz1 = hi.z >> 4;
    for (int cx = cx0; cx <= cx1; ++cx) {
        const int x0 = std::max(lo.x, cx << 4);
        const int x1 = std::min(hi.x, (cx << 4) | 15);
        for (int cz = cz0; cz <= cz1; ++cz) {
            const int z0 = std::max(lo.z, cz << 4);
            const int z1 = std::min(hi.z, (cz << 4) | 15);
            const auto ck = g_nav_cache.get(cx, cz);
            for (int x = x0; x <= x1; ++x) {
                for (int z = z0; z <= z1; ++z) {
                    const int idx = ((x & 15) << 4) | (z & 15);
                    uint64_t m_lo = 0, m_hi = 0;
                    if (ly_lo < 64) {
                        const int hb = std::min(ly_hi, 63);
                        const uint64_t upto  = (hb == 63) ? ~0ULL : ((1ULL << (hb + 1)) - 1ULL);
                        const uint64_t below = (ly_lo == 0) ? 0ULL : ((1ULL << ly_lo) - 1ULL);
                        m_lo = ck->stand_lo[idx] & upto & ~below;
                    }
                    if (ly_hi >= 64) {
                        const int lb = std::max(ly_lo, 64) - 64;
                        const int hb = ly_hi - 64;
                        const uint64_t upto  = (hb == 63) ? ~0ULL : ((1ULL << (hb + 1)) - 1ULL);
                        const uint64_t below = (lb == 0) ? 0ULL : ((1ULL << lb) - 1ULL);
                        m_hi = ck->stand_hi[idx] & upto & ~below;
                    }
                    while (m_lo) {
                        const int bit = std::countr_zero(m_lo);
                        m_lo &= m_lo - 1;
                        seeds.push_back(nav_pack_pos(x, bit - Ydelta, z));
                    }
                    while (m_hi) {
                        const int bit = std::countr_zero(m_hi);
                        m_hi &= m_hi - 1;
                        seeds.push_back(nav_pack_pos(x, 64 + bit - Ydelta, z));
                    }
                }
            }
        }
    }
    if (seeds.empty()) {
        std::cerr << "NavigateToArea: no standable cell in area: ["
                  << lo.x << "," << lo.y << "," << lo.z << "] -> ["
                  << hi.x << "," << hi.y << "," << hi.z << "]\n";
        return outPath;
    }

    // 超大区域等距抽样：种子仍为区域内格子，仅“代价最小终点”的最优性略有让步
    if (seeds.size() > kMaxAreaSeeds) {
        std::vector<uint64_t> sampled;
        sampled.reserve(kMaxAreaSeeds);
        const double stride = double(seeds.size()) / double(kMaxAreaSeeds);
        for (size_t i = 0; i < kMaxAreaSeeds; ++i)
            sampled.push_back(seeds[size_t(double(i) * stride)]);
        seeds.swap(sampled);
    }

    const bool allow_diag = stage.settings.allow_diagonal_movement;
    auto h2box = [lo, hi, allow_diag](const ivec3& p) -> float {
        return detail::nav_h_box(p, lo, hi, allow_diag);
    };
    return detail::nav_bidir_core(s, h2box, seeds, allow_diag, maxNodes);
}

namespace detail {

// 单点导航实现：NavigateTo(Location) 的单点分支与 NavigateTo(ivec3) 兼容接口共用。
// 从 player.position 导航到 destination，返回路径（包含首尾；找不到则返回空向量）。
inline Path navigate_to_point(ivec3 t, int maxNodes) {
    Path outPath;

    ivec3 s(int(std::floor(player.x)), int(std::floor(player.y)), int(std::floor(player.z)));

    if (!SanitizeDestination(s)) {
        std::cerr << "NavigateTo: start cannot be sanitized: "
                  << s.x << "," << s.y << "," << s.z << "\n";
        return outPath;
    }
    if (!SanitizeDestination(t)) {
        std::cerr << "NavigateTo: target cannot be sanitized: "
                  << t.x << "," << t.y << "," << t.z << "\n";
        return outPath;
    }
    if (s == t) {
        outPath.push_back(s);
        return outPath;
    }

    const bool allow_diag = stage.settings.allow_diagonal_movement;
    auto h2t = [t, allow_diag](const ivec3& p) -> float {
        return nav_h_tight(p, t, allow_diag);
    };
    const std::vector<uint64_t> seeds{ nav_pack_pos(t.x, t.y, t.z) };
    return nav_bidir_core(s, h2t, seeds, allow_diag, maxNodes);
}

} // namespace detail

// 统一导航入口：以 Location 作为导航目标。
// 实际区域（is_area 且对角两角不同）等价于 NavigateToArea(loc.min_pos, loc.max_pos)；
// 单点（含 1*1*1 区域）等价于导航到 loc.min_pos，行为与旧版完全一致。
inline Path NavigateTo(const Location& loc, int maxNodes = 200000) {
    return loc.effective_area() ? NavigateToArea(loc.min_pos, loc.max_pos, maxNodes)
                                : detail::navigate_to_point(loc.min_pos, maxNodes);
}

// 兼容接口：临时构建一个单点 Location 后复用统一入口（签名与语义和旧版完全一致）
inline Path NavigateTo(const ivec3& destination, int maxNodes = 200000) {
    Location loc;
    loc.min_pos = loc.max_pos = destination;
    return NavigateTo(loc, maxNodes);
}

} // namespace Navigation
