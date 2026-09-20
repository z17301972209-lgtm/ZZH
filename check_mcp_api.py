import mcp.server.stdio
import inspect
src = inspect.getsource(mcp.server.stdio.stdio_server)
print(src[:2000])
