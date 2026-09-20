@echo off
set PYTHONUTF8=1
set PYTHONIOENCODING=utf-8
set AWP_ROOT242=D:\Program Files\ANSYS Inc\v242
py -u "D:\ai-fluent\.reasonix\skills\ansys-automatic-wwj\scripts\bridge.py" --config "D:\ai-fluent\.reasonix\skills\ansys-automatic-wwj\assets\runtime.local.json" %*
