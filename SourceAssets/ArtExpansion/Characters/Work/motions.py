"""Reuse the role solver with wider hip clearance and start in the working pose."""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'Extras'))
from actions import build,plans
for role in plans:build(role,True)
