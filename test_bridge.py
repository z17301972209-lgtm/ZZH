"""手动测试 Python gRPC 桥接"""
import subprocess
import json
proc = subprocess.Popen(
    ['py', '-u', 'D:\\ai-fluent\\fluent-mcp-server\\src\\fluent_grpc.py'],
    stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
    text=True, encoding='utf-8'
)

# 发送启动命令
import time
time.sleep(1)

cmd = json.dumps({"action": "start", "mode": "gui", "threads": 4, "dimension": 3})
proc.stdin.write(cmd + '\n')
proc.stdin.flush()

# 等待 30 秒，读取输出
import select
start = time.time()
output = ''
while time.time() - start < 40:
    if proc.poll() is not None:
        print("进程已退出")
        break
    line = proc.stdout.readline()
    if line:
        output += line
        print("OUTPUT:", line.rstrip())
        break
    time.sleep(0.5)

if not output:
    print("无输出")
    # 读取 stderr
    stderr = proc.stderr.read()
    print("STDERR:", stderr)

proc.terminate()
