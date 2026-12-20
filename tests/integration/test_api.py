#!/usr/bin/env python3
"""Runs every end-to-end API test module (tests/integration/test_*_api.py).

Usage: test_api.py <path-to-trustbank-binary> <repo-root> [unittest args]
The shared fixture in common.py starts ONE real server process with a throw-away database.
Each test creates its own users (unique e-mails), so tests are independent.
Add a new area by dropping a test_<area>_api.py module next to this file.
"""
import os
import sys
import unittest
import warnings

HERE = os.path.dirname(os.path.abspath(__file__))

if __name__ == "__main__":
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    os.environ["TRUSTBANK_BIN"] = os.path.abspath(sys.argv[1])
    os.environ["TRUSTBANK_ROOT"] = os.path.abspath(sys.argv[2])
    sys.path.insert(0, HERE)
    warnings.simplefilter("ignore", ResourceWarning)
    suite = unittest.defaultTestLoader.discover(HERE, pattern="test_*_api.py", top_level_dir=HERE)
    result = unittest.TextTestRunner(verbosity=2).run(suite)
    sys.exit(0 if result.wasSuccessful() else 1)
