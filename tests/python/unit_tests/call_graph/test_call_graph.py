# Copyright 2026 NWChemEx-Project
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
# http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

import unittest

import pluginplay as pp
import py_test_pluginplay as test_pp

# The call graph of the tests is "SCF" -> "Fock" (bound to both "Guess" and
# "Loop") -> "J" ("J builder") and "K" ("K builder"). The leaves return their
# "Threshold", so "SCF" returns 2 * (1 + 1) = 4 by default.


class Leaf(pp.ModuleBase):
    def __init__(self):
        pp.ModuleBase.__init__(self)
        self.satisfies_property_type(test_pp.OneOut())
        self.add_input("Threshold").set_default(1)

    def run_(self, inputs, submods):
        pt = test_pp.OneOut()
        return pt.wrap_results(self.results(), inputs["Threshold"].value())


class Sum(pp.ModuleBase):
    """Returns the sum of its submodules"""

    def __init__(self, *keys):
        pp.ModuleBase.__init__(self)
        self.satisfies_property_type(test_pp.OneOut())
        self.keys = keys
        for key in keys:
            self.add_submodule(test_pp.OneOut(), key)

    def run_(self, inputs, submods):
        pt = test_pp.OneOut()
        value = sum(submods[key].run_as(pt) for key in self.keys)
        return pt.wrap_results(self.results(), value)


class TestCallGraph(unittest.TestCase):
    def setUp(self):
        self.pt = test_pp.OneOut()
        self.mm = pp.ModuleManager()
        self.mm.add_module("SCF", Sum("Guess", "Loop"))
        self.mm.add_module("Fock", Sum("J builder", "K builder"))
        self.mm.add_module("J", Leaf())
        self.mm.add_module("K", Leaf())
        self.mm.change_submod("SCF", "Guess", "Fock")
        self.mm.change_submod("SCF", "Loop", "Fock")
        self.mm.change_submod("Fock", "J builder", "J")
        self.mm.change_submod("Fock", "K builder", "K")

    def any_locked(self):
        return any(self.mm.at(key).locked() for key in self.mm.keys())

    def test_resolve(self):
        cg = self.mm.resolve("SCF")
        self.assertEqual(cg.nodes(), ["/", "Guess", "J builder", "K builder"])
        self.assertEqual(
            cg.settings(), ["J builder/Threshold", "K builder/Threshold"]
        )
        threshold = cg.input("J builder/Threshold")
        self.assertEqual(threshold.source(), pp.Source.developer())
        self.assertEqual(threshold.value().value(), 1)
        self.assertFalse(cg.locked())

    def test_not_ready(self):
        self.mm.add_module("Unbound", Sum("a"))
        self.assertRaises(RuntimeError, self.mm.resolve, "Unbound")

    def test_change_input(self):
        cg = self.mm.resolve("SCF")
        cg.change_input("J builder/Threshold", 5)
        threshold = cg.input(["J builder", "Threshold"])
        self.assertEqual(threshold.value().value(), 5)
        self.assertEqual(threshold.source(), pp.Source.call_graph())
        sources = [source for source, value in threshold.records()]
        self.assertEqual(
            sources, [pp.Source.call_graph(), pp.Source.developer()]
        )

        # The ModuleManager's module is not changed
        self.assertEqual(self.mm.at("J").inputs()["Threshold"].value(), 1)

    def test_addressing_errors(self):
        cg = self.mm.resolve("SCF")
        self.assertRaises(ValueError, cg.change_input, "Threshold", 2)
        self.assertRaises(IndexError, cg.change_input, "Treshold", 2)
        self.assertRaises(IndexError, cg.input, "/Threshold")

    def test_memoization(self):
        cg = self.mm.resolve("SCF")
        cg.turn_off_memoization("J builder")
        memo = cg.memoization("J builder")
        self.assertFalse(memo.value())
        self.assertEqual(memo.source(), pp.Source.call_graph())
        self.assertTrue(cg.memoization().value())

    def test_split(self):
        cg = self.mm.resolve("SCF")
        cg.split("/Guess")
        self.assertEqual(len(cg.nodes()), 5)
        cg.turn_off_memoization("/Guess")
        self.assertTrue(cg.memoization("/Loop").value())

    def test_run(self):
        cg = self.mm.resolve("SCF")
        cg.change_input("J builder/Threshold", 5)
        self.assertEqual(cg.run_as(self.pt), 12)
        self.assertTrue(cg.locked())
        self.assertTrue(cg.root_module().locked())
        self.assertFalse(self.any_locked())
        self.assertRaises(
            RuntimeError, cg.change_input, "J builder/Threshold", 1
        )
        self.assertNotEqual(cg.profile_info(), "")

        copy = cg.unlocked_copy()
        self.assertFalse(copy.locked())
        copy.change_input("K builder/Threshold", 2)
        self.assertEqual(copy.run_as(self.pt), 14)

    def test_run_through_module_manager(self):
        self.assertEqual(self.mm.run_as(self.pt, "SCF"), 4)
        self.assertFalse(self.any_locked())
        self.mm.change_input("J", "Threshold", 2)
        self.assertEqual(self.mm.run_as(self.pt, "SCF"), 6)
        self.assertEqual(self.mm.at("SCF").run_as(self.pt), 6)
        self.assertFalse(self.any_locked())
