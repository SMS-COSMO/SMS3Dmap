#pragma once
#include "world_data.h"
//#include "test.h"
#include <vector>
#include <queue>
#include <unordered_map>
#include <unordered_set>
#include <tuple>
#include <limits>

// 简单的基于格子的 A* 路径查找头文件（头文件内实现，便于直接使用）
// 说明：使用项目中已有的数据结构（vec3/ivec3、chunks 等）。
// 寻路以方块为单位（整数坐标），将可通行位置定义为：当前格子为空气，且下方格子为非空气（可站立）。

namespace Navigation {

    using Path=std::vector<ivec3>;

    // 判断格子是否“可站立”。要求：格子本身为空（air），且下方不是空气（能站立）。
    inline bool is_walkable(const ivec3& p){
        // chunks 的 y 范围在 world_data.h 中受限，这里直接调用 chunks(...) 得到方块类型
        auto b=chunks(p.x,p.y,p.z);
        if(b.first!=BlockType::air) return false; // 当前不是空气，不能站立
        // 下方格子必须存在且不是空气，允许在地面边缘站立
        auto below=chunks(p.x,p.y-1,p.z);
        return (below.first!=BlockType::air);
    }

    // 与 NavigateTo 中相同的检查：当前格子和上方一格必须为空，且下方不能是空气
    inline bool IsStandableWithHeadroom(const ivec3& p){
        auto cur=chunks(p.x,p.y,p.z);
        if(cur.first!=BlockType::air) return false;
        auto above=chunks(p.x,p.y+1,p.z);
        if(above.first!=BlockType::air) return false;
        auto below=chunks(p.x,p.y-1,p.z);
        if(below.first==BlockType::air) return false;
        return true;
    }

    // 规范化目标点：修正 y 到合法区间并向下寻找可站立位置，最多搜索 256 层
    // 若找到合法站立点则写回 p 并返回 true，否则返回 false
    inline bool SanitizeDestination(ivec3 &p){
        const int minY = -Ydelta;
        const int maxY = 128 - Ydelta - 1;
        if(p.y < minY) p.y = minY;
        if(p.y > maxY) p.y = maxY;
        for(int i=0;i<256;i++){
            if(IsStandableWithHeadroom(p)) return true;
            p.y--;
            if(p.y < minY) break;
        }
        return false;
    }

    // 从 player.position 导航到 destination，返回路径（包含首尾）。
    // 规则：
    // - 人物可站立的格子要求：该格子和其上方一格均为空气（头顶至少2格空间），下方为非空气（可站立）。
    // - 移动限制：相邻格子的高度差绝对值不能超过 1。
    // 若找不到路径，返回空向量。
    inline Path NavigateTo(const ivec3& destination,int maxNodes=200000){
        Path outPath;
        // 起点为 player 的当前位置向下取整
        ivec3 start_i(int(floor(player.x)),int(floor(player.y)),int(floor(player.z)));
        ivec3 s{start_i.x,start_i.y,start_i.z};
        ivec3 t{destination.x,destination.y,destination.z};

        // 启发函数：使用加权曼哈顿距离，竖直方向每格权重为 5（与移动代价一致）
        auto heuristic=[](const ivec3& a,const ivec3& b)->float{
            const int dx=abs(a.x-b.x);
            const int dz=abs(a.z-b.z);
            const int diagonal=min(dx,dz);
            const int straight=max(dx,dz)-diagonal;
            return diagonal*sqrt(2.0f)+straight+5.0f*abs(a.y-b.y);
            };

        // 可站立且头顶有至少两格空间
        auto is_standable_with_headroom=[&](const ivec3& p)->bool{
            // 当前格子和上方格子必须为空气，且下方不能是空气
            auto cur=chunks(p.x,p.y,p.z);
            if(cur.first!=BlockType::air) return false;
            auto above=chunks(p.x,p.y+1,p.z);
            if(above.first!=BlockType::air) return false;
            auto below=chunks(p.x,p.y-1,p.z);
            if(below.first==BlockType::air) return false;
            return true;
            };

        auto has_clearance=[&](const ivec3& p,int height)->bool{
            for(int i=0;i<height;i++)
                if(chunks(p.x,p.y+i,p.z).first!=BlockType::air) return false;
            return true;
        };

        // 向下调整直到可站立（最多 32 层）
        auto adjust_down=[&](ivec3 k)->ivec3{
            for(int i=0;i<32;i++){
                ivec3 p(k.x,k.y,k.z);
                if(is_standable_with_headroom(p)) return k;
                k.y--; // 向下试
            }
            return k;
            };
        // 规范起点/终点：修正 y 到合法范围并向下寻找可站立位置
        if(!SanitizeDestination(s)){
            std::cerr<<"NavigateTo: start cannot be sanitized: "<<s.x<<","<<s.y<<","<<s.z<<"\n";
            return outPath;
        }
        if(!SanitizeDestination(t)){
            std::cerr<<"NavigateTo: target cannot be sanitized: "<<t.x<<","<<t.y<<","<<t.z<<"\n";
            return outPath;
        }

        // 优先队列项：存 f, h（用于 tie-break），和坐标
        struct PQItem{ float f; float h; ivec3 key; };
        // 比较器：优先 f, f 相同时优先 h（更接近目标），再按坐标保证确定性
        struct Cmp{
            bool operator()(PQItem const& a,PQItem const& b) const {
                if(a.f!=b.f) return a.f>b.f;
                if(a.h!=b.h) return a.h>b.h;
                if(a.key.x!=b.key.x) return a.key.x>b.key.x;
                if(a.key.y!=b.key.y) return a.key.y>b.key.y;
                return a.key.z>b.key.z;
            }
        };

        std::priority_queue<PQItem,std::vector<PQItem>,Cmp> open;
        std::unordered_map<ivec3,float> gscore; gscore.reserve(4096);
        std::unordered_map<ivec3,ivec3> came_from; came_from.reserve(4096);
        std::unordered_map<ivec3,float> fscore; fscore.reserve(4096);
        std::unordered_set<ivec3> closed; closed.reserve(4096);

        gscore[s]=0;
        float h=heuristic(s,t);
        fscore[s]=h;
        // 初始项：f = h (g=0), h = heuristic
        open.push({h,h,s});

        int nodes=0;
        const std::array<std::array<int,3>,8> horizDirs={
            std::array<int,3>{1,0,0},std::array<int,3>{-1,0,0},
            std::array<int,3>{0,0,1},std::array<int,3>{0,0,-1},
            std::array<int,3>{1,0,1},std::array<int,3>{1,0,-1},
            std::array<int,3>{-1,0,1},std::array<int,3>{-1,0,-1}
        };

        while(!open.empty()&&nodes<maxNodes){
            auto cur=open.top(); open.pop();
            ivec3 ck=cur.key;
            // 若该节点已被关闭（已展开），跳过，避免重复处理过期的优先队列项
            if(closed.find(ck)!=closed.end()) continue;
            nodes++;
            // 标记为已展开
            closed.insert(ck);
            if(ck==t){
                // 重建路径
                std::vector<ivec3> rev;
                ivec3 curk=ck;
                while(!(curk==s)){
                    rev.emplace_back(curk.x,curk.y,curk.z);
                    curk=came_from[curk];
                }
                rev.emplace_back(s.x,s.y,s.z);
                outPath.assign(rev.rbegin(),rev.rend());
                return outPath;
            }

            float gcur=gscore[ck];
            // 使用类似 Minecraft 的邻居生成：以水平四向为主，允许向上最多 step 高度（1），允许下落若干层
            const int maxClimb = 1; // 最多向上跨越 1 格
            const int maxFall = 1;  // 最多下落 1 格，避免高处下落导致“摔死”

            for(auto& d:horizDirs){
                const bool diagonal=abs(d[0])+abs(d[2])==2;
                if(diagonal&&!stage.settings.allow_diagonal_movement) continue;
                // 对每个水平方向，尝试从向上到向下的可能站立高度（优先向上）
                for(int dy = maxClimb; dy >= -maxFall; --dy){
                    ivec3 nb{ck.x + d[0], ck.y + dy, ck.z + d[2]};
                    // y 范围检查（同时考虑头顶空间）
                    if(nb.y - 1 < -Ydelta || nb.y + 2 >= 128 - Ydelta) continue;

                    // 目标必须为可站立且有头顶空间
                    if(!is_standable_with_headroom(nb)) continue;

                    // 对角移动不能穿过两个正交方块形成的墙角
                    if(diagonal){
                        ivec3 side_a{ck.x+d[0],nb.y,ck.z};
                        ivec3 side_b{ck.x,nb.y,ck.z+d[2]};
                        if(!is_standable_with_headroom(side_a)||
                            !is_standable_with_headroom(side_b)) continue;
                    }

                    // 上台阶：起跳点头顶 3 格净空
					if(nb.y > ck.y && !has_clearance(ck, 3)) continue;

					// 下台阶：目标格上方 3 格净空，避免从高处水平进入时顶头
					if(nb.y < ck.y && !has_clearance(nb, 3)) continue;

                    // 若已在 closed 中，说明已经找到更优或已展开，跳过
                    if(closed.find(nb)!=closed.end()) continue;

                    // 移动代价：水平对角线为根号 2，竖直移动额外增加 5，避雨模式露天额外加成
                    float moveCost=((diagonal?sqrt(2.0f):1.0f)+
                        (nb.y!=ck.y?5.0f:0.0f))*
                        ((stage.settings.navigation_mode==1?
                        	chunks.get_open_air_weight(nb):0)+1);
                    float tentative_g = gcur + moveCost;
                    auto it = gscore.find(nb);
                    if(it==gscore.end() || tentative_g < it->second){
                        came_from[nb] = ck;
                        gscore[nb] = tentative_g;
                        float hnb = heuristic(nb,t);
                        float f = tentative_g + hnb;
                        fscore[nb] = f;
                        open.push({f,hnb,nb});
                    }
                    // 一旦找到一个可站立高度（优先更高的），不再尝试更低的（避免在同一方向生成大量下落候选）
                    break;
                }
            }
        }
        return outPath; // 未找到，返回空
    }
} // namespace Navigation
