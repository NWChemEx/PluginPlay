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
#include <pluginplay/call_graph/module_graph.hpp>
#include <pluginplay/fields/fields.hpp>
#include <pluginplay/module/module_class.hpp>
#include <pluginplay/submodule_request.hpp>
#include <pybind11/operators.h>

namespace pluginplay {
namespace {

/// Exports Setting<T> as @p name, converting values to Python with @p convert
template<typename T, typename ConvertType>
void export_setting(py_module_reference m, const char* name,
                    ConvertType convert) {
    using setting_type = Setting<T>;
    py_class_type<setting_type>(m, name)
      .def("has_value", &setting_type::has_value)
      .def("value",
           [convert](const setting_type& self) {
               self.value(); // Throws if there is no value
               return convert(self.records().front().value);
           })
      .def("source", &setting_type::source)
      .def("records", [convert](const setting_type& self) {
          py::list rv;
          for(const auto& record : self.records())
              rv.append(py::make_tuple(record.source, convert(record.value)));
          return rv;
      });
}

} // namespace

void export_module_graph(py_module_reference m) {
    using kind_type = Source::kind_type;

    py_class_type<Source> source(m, "Source");
    py::enum_<kind_type>(source, "kind_type")
      .value("developer", kind_type::developer)
      .value("plugin", kind_type::plugin)
      .value("driver", kind_type::driver)
      .value("user", kind_type::user)
      .value("call_graph", kind_type::call_graph);
    source.def_static("developer", &Source::developer)
      .def_static("plugin", &Source::plugin, py::arg("name") = "")
      .def_static("driver", &Source::driver, py::arg("path") = "")
      .def_static("user", &Source::user)
      .def_static("call_graph", &Source::call_graph)
      .def("kind", &Source::kind)
      .def("name", &Source::name)
      .def("to_string", &Source::to_string)
      .def("__str__", &Source::to_string)
      .def(py::self == py::self)
      .def(py::self != py::self);

    using input_pointer  = Setting<ModuleInput>::value_pointer;
    using module_pointer = Setting<Module>::value_pointer;
    using bool_pointer   = Setting<bool>::value_pointer;
    export_setting<ModuleInput>(m, "InputSetting", [](const input_pointer& p) {
        return ModuleInput(*p);
    });
    export_setting<Module>(m, "SubmodSetting", [](const module_pointer& p) {
        return std::const_pointer_cast<Module>(p);
    });
    export_setting<bool>(m, "MemoizationSetting",
                         [](const bool_pointer& p) { return *p; });

    py_class_type<ModuleGraph>(m, "ModuleGraph")
      .def("inputs", &ModuleGraph::inputs)
      .def("submods", &ModuleGraph::submods)
      .def("memoizes", &ModuleGraph::memoizes)
      .def("input", &ModuleGraph::input)
      .def("submod", &ModuleGraph::submod)
      .def("memoization", &ModuleGraph::memoization)
      .def(py::self == py::self)
      .def(py::self != py::self);
}

} // namespace pluginplay
