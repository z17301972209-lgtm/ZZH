"""直接测试 PyFluent 启动"""
import sys
sys.stdout.reconfigure(encoding='utf-8')
sys.stderr.reconfigure(encoding='utf-8')

import ansys.fluent.core as pyfluent

try:
    print("正在启动 Fluent (PyFluent)...")
    session = pyfluent.launch_fluent(
        dimension=3,
        mode='solver',
        ui_mode='gui',
        processor_count=4,
    )
    print("Fluent 启动成功!")
    print(f"Session: {session}")
    
    # 测试 TUI
    session.tui("/mesh/info")
    print("TUI 命令执行成功")
    
except Exception as e:
    print(f"错误: {e}")
    import traceback
    traceback.print_exc()
