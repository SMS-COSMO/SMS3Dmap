#pip install anvil-parser2
import anvil
import os
import time


def fmt_time(seconds):
    """把秒数格式化成  x时xx分xx秒 / xx分xx秒"""
    seconds = int(round(max(seconds, 0)))
    h, rem = divmod(seconds, 3600)
    m, s = divmod(rem, 60)
    if h > 0:
        return f"{h}时{m:02d}分{s:02d}秒"
    return f"{m}分{s:02d}秒"
    
class reader:
    @classmethod
    def Chunk(cls, x, y):
        return r"C:\Users\图书馆\Downloads\region\r." + str(x) + "." + str(y) + ".mca"

    region = anvil.Region.from_file(r"C:\Users\图书馆\Downloads\region\r.0.0.mca")
    regionx = 0
    regionz = 0
    chunk = anvil.Chunk.from_region(region, 0, 0)
    chunkx = 0
    chunkz = 0

    @classmethod
    def BlockAt(cls, x, y, z):
        if x // 16 != cls.chunkx or z // 16 != cls.chunkz:
            cls.chunkx = x // 16
            cls.chunkz = z // 16
            if cls.chunkx // 32 != cls.regionx or cls.chunkz // 32 != cls.regionz:
                cls.regionx = cls.chunkx // 32
                cls.regionz = cls.chunkz // 32
                cls.region = anvil.Region.from_file(cls.Chunk(cls.regionx, cls.regionz))
            cls.chunk = anvil.Chunk.from_region(cls.region, cls.chunkx % 32, cls.chunkz % 32)
        return cls.chunk.get_block(x % 16, y, z % 16)
def _bit(props, direction):
    return 1 if str(props.get(direction, 'false')).strip().lower() == 'true' else 0
def _tri(props, direction):
    # 墙的三态连接属性：none→0、low→1、tall→2；缺失或无法识别的值一律按 none 处理
    return {'none': 0, 'low': 1, 'tall': 2}.get(str(props.get(direction, 'none')).strip().lower(), 0)

def get_sv(block):
    if block.id.endswith('_slab'):
        # 直接读取 type，如果缺失则默认为 'bottom'（原版未注明时的默认行为）
        slab_type = str(block.properties.get('type', 'bottom'))
        if slab_type == 'bottom':
            return 0
        elif slab_type == 'top':
            return 1
        elif slab_type == 'double':
            return 2
        else:
            raise ValueError(f"未知的半砖类型: '{slab_type}'，方块: {block.id}")
            
    # 3. 处理楼梯
    elif block.id.endswith('_stairs'):
        props = block.properties
        
        # 如果缺少 facing 或 half，直接报错，让你看到是哪个方块出问题了
        if 'facing' not in props or 'half' not in props:
            raise KeyError(f"方块 {block.id} 缺少 facing 或 half 属性。实际属性: {props}")
            
        facing = str(props['facing'])
        half = str(props['half'])
        # shape 有时可能没有，使用 get 给默认值 'straight'
        shape = str(props.get('shape', 'straight'))
        
        facing_map = {'north': 0, 'south': 1, 'west': 2, 'east': 3}
        half_map = {'bottom': 0, 'top': 1}
        shape_map = {'straight': 0, 'inner_left': 1, 'inner_right': 2, 'outer_left': 3, 'outer_right': 4}
        
        # 直接硬性提取，如果值不对（比如 facing 变成了奇怪的值），这里会直接抛出异常
        try:
            dir_val = facing_map[facing]
            half_val = half_map[half]
            shape_val = shape_map[shape]
        except KeyError as e:
            raise KeyError(f"方块 {block.id} 包含无法识别的属性值: {e}。实际属性: {props}")
            
        return dir_val | (half_val << 2) | (shape_val << 3)
    # 4. 处理栅栏：只取 4 个朝向是否连接，各占一个二进制位   缩进！！
    elif block.id.endswith('_fence'):
        props = block.properties
        return (_bit(props, 'north')
            | (_bit(props, 'south') << 1)
            | (_bit(props, 'west') << 2)
            | (_bit(props, 'east') << 3))
    # 5. 处理玻璃板（含所有染色玻璃板）：只取 4 个朝向是否连接，各占一个二进制位
    #    匹配范围：minecraft:glass_pane、minecraft:<颜色>_stained_glass_pane
    elif block.id.endswith('_pane'):
        props = block.properties
        return (_bit(props, 'north')
            | (_bit(props, 'south') << 1)
            | (_bit(props, 'west') << 2)
            | (_bit(props, 'east') << 3))
        # 6. 处理墙（含所有材质的墙）：四个朝向各有 none/low/tall 三态，各占两个二进制位；
    #    up（墙顶是否有立柱状顶盖）占最高一位
    #    匹配范围：cobblestone_wall、mossy_stone_brick_wall、blackstone_wall 等一切以 _wall 结尾的墙
    elif block.id.endswith('_wall'):
        props = block.properties
        return (_tri(props, 'north')
            | (_tri(props, 'south') << 2)
            | (_tri(props, 'west') << 4)
            | (_tri(props, 'east') << 6))
    return 0
    
try:
    module = "read"

    if module == "read":
        # 坐标范围（等价于原来的 range(4,598) / range(-121,269) / range(-63,52)）
        x_start, x_end = 4, 598
        z_start, z_end = -121, 269
        y_start, y_end = -63, 52

        x_max = x_end - 1                 # 597，用于显示 x/x_max
        total_cols = x_end - x_start      # 总列数，用于计算进度

        start_time = time.time()
        finished_cols = 0

        with open('我的世界深中map方块统计.txt', 'w', encoding='utf-8') as f:
            for block_x in range(x_start, x_end):
                # —— 每当 x 变化（进入新的一列）时，打印一行进度 ——
                progress = finished_cols / total_cols if total_cols else 1.0
                elapsed = time.time() - start_time
                eta = elapsed / progress - elapsed if progress > 0 else 0.0
                print(f"x {block_x}/{x_max}  "
                      f"进度 {progress * 100:6.2f}%  "
                      f"已用 {fmt_time(elapsed)}  "
                      f"预估剩余 {fmt_time(eta)}")

                for block_z in range(z_start, z_end):
                    for block_y in range(y_start, y_end):
                        block = reader.BlockAt(block_x, block_y, block_z)
                        sv=get_sv(block)
                        #print(f"坐标 ({block_x}, {block_y}, {block_z}) 的方块是:", file=f)
                        #print(f"  命名空间: {block.namespace}", file=f)  # minecraft
                        #print(f"  方块ID: {block.id}", file=f)          # stone, dirt 等
                        print(f"{block.id} {sv}", file=f)
                        #print(f"  完整ID: {block.namespace}:{block.id}", file=f)
                        #print(f"  方块状态: {block.properties}", file=f)  # 例如楼梯的方向、植物的生长状态等

                finished_cols += 1
                f.flush()   # 每列结束写盘，中途中断不至于全丢

        print("that finished")

    else:
        block = reader.BlockAt(289, -9 - 44, 267)
        print(f"{block.id}")

except FileNotFoundError:
    print("错误：无法加载区域文件，请检查路径。")
except IndexError:
    print("错误：坐标超出了这个区块的范围或Y轴高度。")
except Exception as e:
    print(f"读取时发生未知错误: {e}")
