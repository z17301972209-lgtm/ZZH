"""直接用 settings.setup 探索 inlet 结构"""
import ansys.fluent.core as pyfluent

# 启动
s = pyfluent.launch_fluent(dimension=3, mode="solver", ui_mode="no_gui", processor_count=4)
s.tui.file.read_case("D:/p1.cas.h5")
s.tui.file.read_data("D:/p1.dat.h5")
print("文件加载完成\n")

# 直接操作 settings 路径
bc = s.settings.setup.boundary_conditions.velocity_inlet["inlet"]
print("bc 类型:", type(bc).__name__)

# 列出 bc 的子属性
for attr in sorted(dir(bc)):
    if not attr.startswith('_') and not callable(getattr(bc, attr, None)):
        try:
            val = getattr(bc, attr)
            print(f"  {attr}: {type(val).__name__}")
        except Exception as e:
            print(f"  {attr}: {e}")

print("\n尝试直接设值:")
try:
    bc.momentum.velocity = 0.1
    print("  velocity=0.1 OK!")
except Exception as e:
    print(f"  momentum.velocity: {e}")

try:
    bc.thermal.t = 323.15
    print("  temperature=323.15 OK!")
except Exception as e:
    print(f"  thermal.t: {e}")

s.exit()
