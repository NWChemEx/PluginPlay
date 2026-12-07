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
#include <string>
#include <tuple>
#include <utility>

namespace pluginplay {

/** @brief Who set the value of a setting.
 *
 *  Every value of an input, submodule binding, and memoization flag of a
 *  module is stored with its source. The kinds of sources, from lowest to
 *  highest precedence, are:
 *
 *  - developer: the module's developer, in the module's constructor;
 *  - plugin: a plugin, named by the plugin's name;
 *  - driver: a driver, named by its path in the call graph;
 *  - user: the user, through a module, a ModuleMap, or the ModuleManager; and
 *  - call_graph: the user, through a CallGraph, *i.e.*, for one calculation.
 *
 *  The value of a setting is the value of the source with the highest
 *  precedence. Values from sources of the same kind are ranked by when they
 *  were set, the latest winning.
 */
class Source {
public:
    /// The kinds of sources, from lowest to highest precedence
    enum class kind_type { developer, plugin, driver, user, call_graph };

    /// Type used for the name of a source
    using name_type = std::string;

    /// The developer of the module. No throw guarantee.
    static Source developer() noexcept { return Source(kind_type::developer); }

    /** @brief The plugin named @p name.
     *
     *  @param[in] name The name of the plugin. Defaults to the empty name,
     *                  used for plugins whose name is not set yet.
     *
     *  @throw None No throw guarantee.
     */
    static Source plugin(name_type name = {}) noexcept {
        return Source(kind_type::plugin, std::move(name));
    }

    /** @brief The driver at @p path.
     *
     *  @param[in] path The path of the driver in the call graph.
     *
     *  @throw None No throw guarantee.
     */
    static Source driver(name_type path = {}) noexcept {
        return Source(kind_type::driver, std::move(path));
    }

    /// The user. No throw guarantee.
    static Source user() noexcept { return Source(kind_type::user); }

    /// The user, through a CallGraph. No throw guarantee.
    static Source call_graph() noexcept {
        return Source(kind_type::call_graph);
    }

    /// The kind of source *this is. No throw guarantee.
    kind_type kind() const noexcept { return m_kind_; }

    /** @brief The name of the source.
     *
     *  @return The name of the plugin or the path of the driver. Empty for the
     *          other kinds of sources.
     *
     *  @throw None No throw guarantee.
     */
    const name_type& name() const noexcept { return m_name_; }

    /** @brief A string representation of *this.
     *
     *  @return The kind, followed by the name in quotes if *this has one,
     *          *e.g.*, `plugin "scf"`.
     *
     *  @throw std::bad_alloc if there is a problem allocating the string.
     *                        Strong throw guarantee.
     */
    std::string to_string() const {
        std::string rv;
        switch(m_kind_) {
            case kind_type::developer: rv = "developer"; break;
            case kind_type::plugin: rv = "plugin"; break;
            case kind_type::driver: rv = "driver"; break;
            case kind_type::user: rv = "user"; break;
            case kind_type::call_graph: rv = "call graph"; break;
        }
        if(!m_name_.empty()) rv += " \"" + m_name_ + "\"";
        return rv;
    }

    /** @brief Is *this the same source as @p rhs?
     *
     *  @param[in] rhs The source to compare to.
     *
     *  @return True if *this and @p rhs have the same kind and name, and false
     *          otherwise.
     *
     *  @throw None No throw guarantee.
     */
    bool operator==(const Source& rhs) const noexcept {
        return std::tie(m_kind_, m_name_) == std::tie(rhs.m_kind_, rhs.m_name_);
    }

    /// Is *this a different source than @p rhs? No throw guarantee.
    bool operator!=(const Source& rhs) const noexcept {
        return !(*this == rhs);
    }

private:
    /// Makes a source of kind @p kind named @p name
    explicit Source(kind_type kind, name_type name = {}) noexcept :
      m_kind_(kind), m_name_(std::move(name)) {}

    /// The kind of source
    kind_type m_kind_;

    /// The name of the plugin or path of the driver
    name_type m_name_;
};

} // namespace pluginplay
