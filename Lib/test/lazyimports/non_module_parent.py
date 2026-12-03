# Copyright (c) Meta, Inc. and its affiliates. All Rights Reserved
# File added for Lazy Imports

"""
A stand-in in sys.modules that is not a module gets no lazy submodules: nothing
would resolve them, so importing beneath it is eager.
"""
import self
import sys
import types

stub = types.SimpleNamespace(__name__="stub_parent")
leaf = object()
sys.modules["stub_parent"] = stub
sys.modules["stub_parent.leaf"] = leaf

import stub_parent.leaf as imported

self.assertIs(imported, leaf)
self.assertNotIn("leaf", vars(stub))
