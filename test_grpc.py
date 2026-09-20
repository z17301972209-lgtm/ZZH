"""测试 PyFluent gRPC 桥接"""
import json
import sys
sys.stdout = open(sys.stdout.fileno(), 'w', encoding='utf-8', buffering=1)

from fluent_grpc import handle_cmd

# 测试 1: 启动 Fluent GUI
print('=== 测试 1: 启动 Fluent ===')
result = handle_cmd({'action': 'start', 'mode': 'gui', 'threads': 4, 'version': '24.2'})
print(json.dumps(result))
print('DONE', flush=True)
