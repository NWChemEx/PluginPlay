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

#pragma once
#include "../export_pluginplay.hpp"
#include <pluginplay/call_graph/address.hpp>
#include <string>

namespace pluginplay {

/// Converts @p address, a string or a list of keys, to an Address
inline Address to_address(const py::object& address) {
    if(py::isinstance<py::str>(address))
        return Address(address.cast<std::string>());
    return Address(address.cast<Address::key_list>());
}

void export_call_graph_request(py_module_reference m);

void export_module_graph(py_module_reference m);

void export_call_graph_class(py_module_reference m);

inline void export_call_graph(py_module_reference m) {
    export_module_graph(m);
    export_call_graph_class(m);
    export_call_graph_request(m);
}

} // namespace pluginplay
