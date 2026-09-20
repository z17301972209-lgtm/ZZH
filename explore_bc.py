"""探索 PyFluent 多相流边界条件的 API"""
import ansys.fluent.core as pyfluent
from ansys.fluent.core.solver import VelocityInlet

print("PyFluent 版本:", pyfluent.__version__)

# 检查 VelocityInlet 的构造函数签名
import inspect
try:
    sig = inspect.signature(VelocityInlet.__init__)
    print("VelocityInlet 参数:", sig)
except:
    pass

# 列出 VelocityInlet 的所有方法
methods = [m for m in dir(VelocityInlet) if not m.startswith('_')]
print("\nVelocityInlet 方法/属性:", methods[:30])
