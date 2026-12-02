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


class AProvider(pp.ModuleBase):
    def __init__(self):
        pp.ModuleBase.__init__(self)
        self.satisfies_property_type(test_pp.OneInOneOut())

    def run_(self, inputs, submods):
        pt = test_pp.OneInOneOut()
        (i0,) = pt.unwrap_inputs(inputs)
        return pt.wrap_results(self.results(), i0)


class AConsumer(pp.ModuleBase):
    def __init__(self):
        pp.ModuleBase.__init__(self)
        self.satisfies_property_type(test_pp.OneInOneOut())
        self.add_submodule(test_pp.OneInOneOut(), "sub")

    def run_(self, inputs, submods):
        pt = test_pp.OneInOneOut()
        (i0,) = pt.unwrap_inputs(inputs)
        return pt.wrap_results(self.results(), i0)


class MyPlugin(pp.Plugin):
    def __init__(self):
        pp.Plugin.__init__(self)
        self.set_name("my_plugin")
        self.add_module("Provider", AProvider())
        self.add_module("Consumer", AConsumer())
        self.change_submod("Consumer", "sub", "Provider")


class TestSource(unittest.TestCase):
    def test_factories(self):
        self.assertEqual(
            pp.Source.developer().kind(), pp.Source.kind_type.developer
        )
        self.assertEqual(pp.Source.plugin("scf").name(), "scf")
        self.assertEqual(pp.Source.plugin().name(), "")
        self.assertEqual(pp.Source.driver("/SCF").name(), "/SCF")
        self.assertEqual(pp.Source.user().kind(), pp.Source.kind_type.user)
        self.assertEqual(
            pp.Source.call_graph().kind(), pp.Source.kind_type.call_graph
        )

    def test_str(self):
        self.assertEqual(str(pp.Source.plugin("scf")), 'plugin "scf"')
        self.assertEqual(str(pp.Source.user()), "user")

    def test_comparisons(self):
        self.assertEqual(pp.Source.plugin("a"), pp.Source.plugin("a"))
        self.assertNotEqual(pp.Source.plugin("a"), pp.Source.plugin("b"))


class TestModuleGraph(unittest.TestCase):
    def setUp(self):
        self.mm = pp.ModuleManager()
        self.mm.add_module("Provider", AProvider())
        self.mm.add_module("Consumer", AConsumer())

    def test_developer_settings(self):
        graph = self.mm.at("Provider").module_graph()
        self.assertFalse(graph.input("Option 1").has_value())
        self.assertTrue(graph.memoizes())
        memo = graph.memoization()
        self.assertTrue(memo.value())
        self.assertEqual(memo.source(), pp.Source.developer())
        consumer = self.mm.at("Consumer").module_graph()
        self.assertFalse(consumer.submod("sub").has_value())

    def test_user_settings(self):
        self.mm.change_input("Provider", "Option 1", 2)
        self.mm.change_submod("Consumer", "sub", "Provider")

        option = self.mm.at("Provider").module_graph().input("Option 1")
        self.assertEqual(option.source(), pp.Source.user())
        self.assertEqual(option.value().value(), 2)
        self.assertEqual(len(option.records()), 1)
        source, value = option.records()[0]
        self.assertEqual(source, pp.Source.user())
        self.assertEqual(value.value(), 2)

        sub = self.mm.at("Consumer").module_graph().submod("sub")
        self.assertEqual(sub.source(), pp.Source.user())
        self.assertEqual(sub.value(), self.mm.at("Provider"))

    def test_memoization(self):
        provider = self.mm.at("Provider")
        provider.turn_off_memoization()
        memo = provider.module_graph().memoization()
        self.assertFalse(memo.value())
        self.assertEqual(memo.source(), pp.Source.user())
        sources = [source for source, value in memo.records()]
        self.assertEqual(sources, [pp.Source.user(), pp.Source.developer()])

    def test_plugin_settings(self):
        mm = pp.ModuleManager()
        mm.load_plugin(MyPlugin())
        sub = mm.at("Consumer").module_graph().submod("sub")
        self.assertEqual(sub.source(), pp.Source.plugin("my_plugin"))

        # The user's binding wins, and the plugin's is kept
        mm.add_module("Other", AProvider())
        mm.change_submod("Consumer", "sub", "Other")
        sub = mm.at("Consumer").module_graph().submod("sub")
        self.assertEqual(sub.value(), mm.at("Other"))
        sources = [source for source, value in sub.records()]
        self.assertEqual(
            sources, [pp.Source.user(), pp.Source.plugin("my_plugin")]
        )

    def test_unknown_settings(self):
        graph = self.mm.at("Provider").module_graph()
        self.assertRaises(IndexError, graph.input, "Not an input")
        self.assertRaises(IndexError, graph.submod, "Not a submodule")

    def test_no_value(self):
        option = self.mm.at("Provider").module_graph().input("Option 1")
        self.assertRaises(RuntimeError, option.value)
        self.assertRaises(RuntimeError, option.source)
