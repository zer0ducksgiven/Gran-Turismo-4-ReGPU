"""For same-size IRX/ERX files that differ between retail and beta, report the number of differing bytes
and the first/last offsets. usage: py -3 -I tools/lowlevel_irxdiff.py"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lowlevel_irx as L  # prints tables on import (acceptable)
