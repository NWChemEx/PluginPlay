/*
 * Copyright 2026 NWChemEx-Project
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "export_call_graph.hpp"
#include <pluginplay/any/any.hpp>
#include <pluginplay/call_graph/call_graph_class.hpp>
#include <pluginplay/python/python_wrapper.hpp>
#include <pybind11/stl.h>

namespace pluginplay {
namespace {

/// Converts @p address, a string or a list of keys, to an Address
Address to_address(const py::object& address) {
    if(py::isinstance<py::str>(address))
        return Address(address.cast<std::string>());
    return Address(address.cast<Address::key_list>());
}

} // namespace

void export_call_graph_class(py_module_reference m) {
    using python::PythonWrapper;
    py::object root = py::str("");

    py_class_type<CallGraph>(m, "CallGraph")
      .def("settings", &CallGraph::settings)
      .def("input",
           [](const CallGraph& self, py::object address) {
               return self.input(to_address(address));
           })
      .def("submod",
           [](const CallGraph& self, py::object address) {
               return self.submod(to_address(address));
           })
      .def(
        "memoization",
        [](const CallGraph& self, py::object address) {
            return self.memoization(to_address(address));
        },
        py::arg("address") = root)
      .def("change_input",
           [](CallGraph& self, py::object address, py::object value) {
               self.change_input(to_address(address),
                                 any::make_any_field<PythonWrapper>(value));
           })
      .def(
        "turn_off_memoization",
        [](CallGraph& self, py::object address) {
            self.turn_off_memoization(to_address(address));
        },
        py::arg("address") = root)
      .def(
        "turn_on_memoization",
        [](CallGraph& self, py::object address) {
            self.turn_on_memoization(to_address(address));
        },
        py::arg("address") = root)
      .def("split", [](CallGraph& self,
                       py::object address) { self.split(to_address(address)); })
      .def("inactive_settings", &CallGraph::inactive_settings)
      .def("nodes", &CallGraph::nodes)
      .def("lock", &CallGraph::lock)
      .def("locked", &CallGraph::locked)
      .def("unlocked_copy", &CallGraph::unlocked_copy)
      .def(
        "root_module",
        [](CallGraph& self) { return self.root_module().shared_from_this(); })
      // Runs the root's materialized module, as Module.run_as does
      .def("run_as",
           [](CallGraph& self, py::object pt, py::args args) {
               auto root = py::cast(self.root_module().shared_from_this());
               return root.attr("run_as")(pt, *args);
           })
      .def("run", &CallGraph::run, py::arg("inputs") = type::input_map{})
      .def("profile_info", &CallGraph::profile_info);
}

} // namespace pluginplay
