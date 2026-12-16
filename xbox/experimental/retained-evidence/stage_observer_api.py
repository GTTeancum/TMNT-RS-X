"""Expose the same bounded stage-plan grammar without staging anything."""
from pathlib import Path
from runpy import run_path

role_plan = run_path(str(Path(__file__).with_name("stage-observer.py")))["plan"]
