"""PyFluent 快速入门演示"""
import ansys.fluent.core as pyfluent

# 1. 启动 Fluent 会话
session = pyfluent.launch_fluent(
    version="24.2",
    precision="double",
    processor_count=4,
    mode="solver"  # solver | meshing
)
print(f"Fluent 已启动: {session}")

# 2. 执行 TUI 命令
session.tui.mesh.check()
print("网格检查完成")

# 3. 模型设置（TUI 方式）
session.tui.define.models.multiphase("volume-of-fluid", 2, "implicit", "sharp")
session.tui.define.models.energy("yes")
print("多相流+能量方程已开启")

# 4. 蒸发冷凝设置
session.tui.define.models.multiphase.interaction.mass_transfer(
    1, 2, "evaporation-condensation", "lee", 0.1, 0.1, 373.15
)
print("蒸发冷凝模型已设置")

# 5. 边界条件
session.tui.define.boundary_conditions.velocity_inlet.inlet(
    "velocity", 0.1, "temperature", 373.15
)
session.tui.define.boundary_conditions.wall.hot_wall.thermal.temperature(473)
print("边界条件已设置")

# 6. 初始化与计算
session.tui.solve.initialize.initialize_flow()
session.tui.solve.set("time-step", 1e-5)
session.tui.solve.set("max-iterations-per-time-step", 30)
print("初始化完成")

# 7. 获取结果
print(f"\n当前设置:")
print(f"  模型: VOF + Energy + Evaporation-Condensation")
print(f"  时间步长: 1e-5 s")
print(f"  壁温: 473 K")

# 8. 关闭
session.exit()
print("\nFluent 会话已关闭")
