# Copyright (c) Meta, Inc. and its affiliates. All Rights Reserved
# File added for Lazy Imports

"""
A submodule re-imported after leaving sys.modules replaces the stale
attribute on its parent package
"""
import self
import importlib
import sys

import test.lazyimports.data.metasyntactic.waldo as waldo
waldo.Waldo
import test.lazyimports.data.metasyntactic.waldo.fred

stale = waldo.fred
del sys.modules["test.lazyimports.data.metasyntactic.waldo.fred"]
fresh = importlib.import_module("test.lazyimports.data.metasyntactic.waldo.fred")

self.assertIsNot(fresh, stale)
self.assertIs(waldo.fred, fresh)
