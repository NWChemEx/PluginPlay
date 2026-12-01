/*
 * Copyright 2023 NWChemEx-Project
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

#include "../export_pluginplay.hpp"
#include <pluginplay/call_graph/call_graph_request.hpp>
#include <pluginplay/module/module_class.hpp>
#include <pluginplay/property_type/python_only_property_type.hpp>
#include <pluginplay/python/py_type_info.hpp>
#include <pluginplay/submodule_request.hpp>

namespace pluginplay {

pybind11::object py_module_run_as(Module& self, pybind11::object pt,
                                  pybind11::args args) {
    pybind11::dict py_inps = pt.attr("inputs")();
    if(args.size()) py_inps = pt.attr("wrap_inputs")(py_inps, *args);
    auto cxx_inps            = py_inps.cast<type::input_map>();
    auto cxx_rvs             = self.run(cxx_inps);
    pybind11::tuple rv_tuple = pt.attr("unwrap_results")(cxx_rvs);
    return rv_tuple.size() != 1 ? rv_tuple : pybind11::object(rv_tuple[0]);
}

/// Same purpose as py_module_run_as, but for PythonOnlyPropertyType. Unlike
/// the generic duck-typed path above, this goes through
/// Module::run_as(const python::PythonOnlyPropertyType&, ...), which checks
/// (by name) that the module actually satisfies @p pt before running it.
pybind11::object py_module_run_as_python_only(
  Module& self, const python::PythonOnlyPropertyType& pt, pybind11::args args) {
    auto rv = self.run_as(pt, args);
    pybind11::tuple rv_tuple(rv.size());
    for(std::size_t i = 0; i < rv.size(); ++i)
        rv_tuple[i] = rv[i].unwrap<pybind11::object>();
    return rv_tuple.size() != 1 ? pybind11::object(rv_tuple) :
                                  pybind11::object(rv_tuple[0]);
}

void export_module_class(py_module_reference m) {
    using ready_fxn = bool (Module::*)(const type::input_map&) const;
    // Links the submodule (shares it) rather than copying it, as in C++
    using change_submod_fxn =
      void (Module::*)(type::key, std::shared_ptr<Module>);

    // Python handles share ownership of modules, so a handle stays valid if
    // the module is erased from its map or replaced as a submodule
    py_class_type<Module, std::shared_ptr<Module>>(m, "Module")
      .def(pybind11::init<>())
      .def("unlocked_copy", &Module::unlocked_copy)
      .def("has_module", &Module::has_module)
      .def("has_description", &Module::has_description)
      .def("has_name", &Module::has_name)
      .def("locked", &Module::locked)
      .def("list_not_ready", &Module::list_not_ready,
           pybind11::arg("in_inputs") = type::input_map{})
      .def("ready", static_cast<ready_fxn>(&Module::ready),
           pybind11::arg("inps") = type::input_map{})
      .def("ready",
           [](Module& self, pybind11::object pt) {
               auto py_inputs = pt.attr("inputs")();
               return self.ready(py_inputs.cast<type::input_map>());
           })
      .def("reset_cache", &Module::reset_cache)
      .def("reset_internal_cache", &Module::reset_internal_cache)
      .def("is_memoizable", &Module::is_memoizable)
      .def("turn_off_memoization", &Module::turn_off_memoization)
      .def("turn_on_memoization", &Module::turn_on_memoization)
      .def("lock", &Module::lock)
      .def("is_driver", &Module::is_driver)
      .def("module_graph", &Module::module_graph,
           pybind11::return_value_policy::reference_internal)
      .def(
        "call_graph_request",
        [](Module& self) -> CallGraphRequest& {
            return self.call_graph_request();
        },
        pybind11::return_value_policy::reference_internal)
      .def("inactive_settings", &Module::inactive_settings)
      .def("results", &Module::results)
      .def("inputs", &Module::inputs)
      .def("submods", &Module::submods)
      .def("property_types",
           [](Module& self) {
               std::set<python::PyTypeInfo> rv;
               for(const auto& pt : self.property_types())
                   rv.emplace(python::PyTypeInfo(pt));
               return rv;
           })
      .def("python_property_types", &Module::python_property_types)
      .def("description", &Module::description)
      .def("citations", &Module::citations)
      .def("get_name",
           [](Module& self) {
               try {
                   return self.get_name();
               } catch(const std::bad_optional_access& e) {
                   throw std::runtime_error("No Name Set");
               }
           })
      .def("set_name", &Module::set_name)
      .def("change_input",
           [](Module& m, std::string key, pybind11::object o) {
               m.change_input(key,
                              any::make_any_field<python::PythonWrapper>(o));
           })
      .def("change_submod",
           static_cast<change_submod_fxn>(&Module::change_submod))
      .def("run_as",
           [](Module& self, pybind11::object pt) {
               if(pybind11::isinstance<python::PythonOnlyPropertyType>(pt))
                   return py_module_run_as_python_only(
                     self, pt.cast<const python::PythonOnlyPropertyType&>(),
                     pybind11::args{});
               return py_module_run_as(self, pt, pybind11::args{});
           })
      .def("run_as",
           [](Module& self, pybind11::object pt, pybind11::args args) {
               if(pybind11::isinstance<python::PythonOnlyPropertyType>(pt))
                   return py_module_run_as_python_only(
                     self, pt.cast<const python::PythonOnlyPropertyType&>(),
                     std::move(args));
               return py_module_run_as(self, pt, std::move(args));
           })
      .def("run", &Module::run)
      .def("profile_info", &Module::profile_info)
      .def("submod_uuids", &Module::submod_uuids)
      .def("uuid", &Module::uuid)
      .def(pybind11::self == pybind11::self)
      .def(pybind11::self != pybind11::self);

    m.def("print_not_ready", &print_not_ready, pybind11::arg("mod"),
          pybind11::arg("ps")     = type::input_map{},
          pybind11::arg("indent") = "");
}

} // namespace pluginplay
