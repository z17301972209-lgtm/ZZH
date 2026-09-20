import mcp.types as types
import inspect
src = inspect.getsource(types.TextContent)
print(src[:1000])
