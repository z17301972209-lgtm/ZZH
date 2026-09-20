"""通过 PyFluent API 导出结果信息"""
import sys, json
sys.stdout.reconfigure(encoding='utf-8')
sys.stderr.reconfigure(encoding='utf-8')

import ansys.fluent.core as pyfluent

try:
    # 连接到已有的 Fluent 会话
    session = pyfluent.launch_fluent(
        dimension=3, mode='solver',
        ui_mode='gui', processor_count=4,
    )
    
    # 加载文件
    session.tui.file.read_case("D:/p1.cas.h5")
    session.tui.file.read_data("D:/p1.dat.h5")
    
    # 获取区域信息
    zones = list(session.fields.field_info.get_zones())
    
    # 获取一些关键结果
    result = {
        'success': True,
        'zones': str(zones),
    }
    
except Exception as e:
    result = {'success': False, 'error': str(e)}

print(json.dumps(result, ensure_ascii=False))
