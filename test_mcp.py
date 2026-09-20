"""MCP stdio 协议测试: 对给定服务器命令执行 initialize + tools/list"""
import json, queue, subprocess, sys, threading, time, os

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    sys.stderr.reconfigure(encoding="utf-8", errors="replace")

CWD = r"D:\ai-fluent"

def reader(stream, q, tag):
    try:
        for line in stream:
            q.put((tag, line))
    except Exception:
        pass
    finally:
        q.put((tag, None))

def send(proc, obj):
    proc.stdin.write(json.dumps(obj) + "\n")
    proc.stdin.flush()

def wait_for(q, target_id, timeout):
    deadline = time.time() + timeout
    while time.time() < deadline:
        remaining = deadline - time.time()
        if remaining <= 0:
            raise TimeoutError(f"等待 id={target_id} 响应超时")
        try:
            tag, line = q.get(timeout=remaining)
        except queue.Empty:
            raise TimeoutError(f"等待 id={target_id} 响应超时")
        if line is None:
            continue
        line = line.strip()
        if not line:
            continue
        try:
            obj = json.loads(line)
        except Exception:
            print(f"    [非JSON输出/{tag}] {line[:200]}")
            continue
        if obj.get("id") == target_id:
            return obj
    raise TimeoutError(f"等待 id={target_id} 响应超时")

def test_server(cmd, label, init_timeout=180):
    print(f"\n{'='*70}\n测试: {label}\n命令: {cmd}\n{'='*70}")
    proc = subprocess.Popen(
        cmd,
        stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
        text=True, encoding="utf-8", errors="replace", bufsize=1,
        cwd=CWD, shell=(cmd is str),
    )
    q = queue.Queue()
    threading.Thread(target=reader, args=(proc.stdout, q, "stdout"), daemon=True).start()
    threading.Thread(target=reader, args=(proc.stderr, q, "stderr"), daemon=True).start()

    try:
        # 1. initialize
        send(proc, {"jsonrpc": "2.0", "id": 1, "method": "initialize",
                    "params": {"protocolVersion": "2024-11-05", "capabilities": {},
                               "clientInfo": {"name": "dsh-mcp-test", "version": "1.0"}}})
        resp = wait_for(q, 1, init_timeout)
        if "error" in resp:
            print(f"[失败] initialize 返回错误: {resp['error']}")
            return False
        info = resp.get("result", {})
        print(f"[OK] initialize 成功: 协议版本={info.get('protocolVersion')}")
        print(f"     serverInfo = {json.dumps(info.get('serverInfo', {}), ensure_ascii=False)}")
        print(f"     capabilities = {json.dumps(info.get('capabilities', {}), ensure_ascii=False)}")

        # 2. initialized 通知
        send(proc, {"jsonrpc": "2.0", "method": "notifications/initialized"})

        # 3. tools/list
        send(proc, {"jsonrpc": "2.0", "id": 2, "method": "tools/list"})
        resp = wait_for(q, 2, init_timeout)
        if "error" in resp:
            print(f"[失败] tools/list 返回错误: {resp['error']}")
            return False
        tools = resp.get("result", {}).get("tools", [])
        print(f"[OK] tools/list 成功, 共 {len(tools)} 个工具:")
        for t in tools:
            desc = (t.get("description") or "").replace("\n", " ")[:90]
            print(f"     - {t['name']}: {desc}")
        return True
    except TimeoutError as e:
        print(f"[失败] {e}")
        return False
    except Exception as e:
        print(f"[失败] 异常: {type(e).__name__}: {e}")
        return False
    finally:
        try:
            proc.terminate()
        except Exception:
            pass
        time.sleep(1)
        try:
            if proc.poll() is None:
                proc.kill()
        except Exception:
            pass

def call_tool(cmd, label, tool, args, timeout=180, keep=False):
    """对指定工具发起 tools/call 并打印返回结果; keep=True 时不终止子进程"""
    print(f"\n{'='*70}\n调用工具: {label} :: {tool}\n参数: {json.dumps(args, ensure_ascii=False)}\n{'='*70}")
    proc = subprocess.Popen(
        cmd,
        stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
        text=True, encoding="utf-8", errors="replace", bufsize=1,
        cwd=CWD, shell=(cmd is str),
    )
    q = queue.Queue()
    threading.Thread(target=reader, args=(proc.stdout, q, "stdout"), daemon=True).start()
    threading.Thread(target=reader, args=(proc.stderr, q, "stderr"), daemon=True).start()
    try:
        send(proc, {"jsonrpc": "2.0", "id": 1, "method": "initialize",
                    "params": {"protocolVersion": "2024-11-05", "capabilities": {},
                               "clientInfo": {"name": "dsh-mcp-test", "version": "1.0"}}})
        wait_for(q, 1, timeout)
        send(proc, {"jsonrpc": "2.0", "method": "notifications/initialized"})
        send(proc, {"jsonrpc": "2.0", "id": 2, "method": "tools/call",
                    "params": {"name": tool, "arguments": args}})
        resp = wait_for(q, 2, timeout)
        if "error" in resp:
            print(f"[失败] tools/call 返回错误: {json.dumps(resp['error'], ensure_ascii=False)}")
            return False
        result = resp.get("result", {})
        is_err = result.get("isError", False)
        print(f"[{'失败' if is_err else 'OK'}] tools/call 返回 (isError={is_err}):")
        for c in result.get("content", []):
            print(f"     [{c.get('type')}] {c.get('text', '')[:2000]}")
        if result.get("structuredContent"):
            print(f"     structuredContent = {json.dumps(result['structuredContent'], ensure_ascii=False)[:2000]}")
        return not is_err
    except TimeoutError as e:
        print(f"[失败] {e}")
        return False
    except Exception as e:
        print(f"[失败] 异常: {type(e).__name__}: {e}")
        return False
    finally:
        if not keep:
            try:
                proc.terminate()
            except Exception:
                pass
            time.sleep(1)
            try:
                if proc.poll() is None:
                    proc.kill()
            except Exception:
                pass

PDFCO_CMD = [r"C:\Users\Lenovo\AppData\Local\Packages\PythonSoftwareFoundation.Python.3.13_qbz5n2kfra8p0\LocalCache\local-packages\Python313\Scripts\mcparmory-pdfco.exe"]
FLUENT_CMD = [r"D:\ai-fluent\run_fluent_mcp.bat"]

if __name__ == "__main__":
    which = sys.argv[1] if len(sys.argv) > 1 else "all"
    results = []
    if which in ("all", "pdfco"):
        results.append(("pdfco", test_server(PDFCO_CMD, "pdfco (PDF MCP)", 120)))
    if which in ("all", "fluent"):
        results.append(("fluent", test_server(FLUENT_CMD, "fluent (PyFluent Assistant MCP)", 240)))
    if which == "call":
        server = sys.argv[2]
        tool = sys.argv[3]
        raw = sys.argv[4] if len(sys.argv) > 4 else "{}"
        if raw.startswith("@"):
            with open(raw[1:], encoding="utf-8") as f:
                raw = f.read()
        args = json.loads(raw)
        cmd = PDFCO_CMD if server == "pdfco" else FLUENT_CMD
        results.append((f"{server}::{tool}", call_tool(cmd, server, tool, args, 240)))
    elif which == "call_keep":
        # 调用工具后保持 MCP 服务器进程存活，不终止（用于保持 Fluent 会话）
        server = sys.argv[2]
        tool = sys.argv[3]
        raw = sys.argv[4] if len(sys.argv) > 4 else "{}"
        if raw.startswith("@"):
            with open(raw[1:], encoding="utf-8") as f:
                raw = f.read()
        args = json.loads(raw)
        cmd = PDFCO_CMD if server == "pdfco" else FLUENT_CMD
        keep_hours = float(sys.argv[5]) if len(sys.argv) > 5 else 12
        ok = call_tool(cmd, server, tool, args, 240, keep=True)
        if ok and server == "fluent":
            print(f"\n[保持] MCP 服务器保持运行 {keep_hours} 小时，Fluent 会话将保持活跃...")
            time.sleep(keep_hours * 3600)
    print("\n" + "=" * 70)
    for name, ok in results:
        print(f"结果: {name} -> {'✅ 通过' if ok else '❌ 失败'}")
