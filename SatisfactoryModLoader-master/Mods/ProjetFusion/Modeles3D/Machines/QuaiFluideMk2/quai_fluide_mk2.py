"""Quai à fluide Mk2 (2026-12-23) : même script que le quai de fret Mk2 (../QuaiFretMk2/quai_fret_mk2.py), base SM_DockingPlatform_02,
raccords de tuyau et sphères de détente à turbine sur les tours."""
import os, runpy
os.environ["PF_QUAI"] = "fluide"
runpy.run_path(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "QuaiFretMk2", "quai_fret_mk2.py"), run_name="__main__")
