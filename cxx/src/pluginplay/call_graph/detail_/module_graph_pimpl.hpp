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
#include <memory>
#include <pluginplay/call_graph/module_graph.hpp>
#include <pluginplay/fields/fields.hpp>
#include <pluginplay/submodule_request.hpp>
#include <utilities/containers/case_insensitive_map.hpp>
#include <utility>
#include <vector>

namespace pluginplay::detail_ {

/** @brief The state of a ModuleGraph.
 *
 *  Each setting stores one record per source that set it, in the order they
 *  were set. The developer's values are not stored here; they are read from
 *  the ModuleBase.
 *
 *  For the module to run, the value of each setting is also kept in the maps
 *  m_inputs, m_submods, and m_memoizes, which are updated whenever a record
 *  changes. An input in m_inputs refers to the value of the record that wins,
 *  or to the developer's default, rather than copying it. The records are
 *  immutable, and are only released after m_inputs stops referring to them.
 *
 *  The maps are public so that ModulePIMPL can read them, and so that the
 *  modules materialized for a CallGraph can bind their submodules to other
 *  materialized modules directly.
 */
class ModuleGraphPIMPL {
public:
    /// How the developer's settings are held
    using base_pointer = ModuleGraph::base_pointer;

    /// How bound modules are held
    using module_pointer = std::shared_ptr<Module>;

    /// How the values of inputs are held
    using input_pointer = std::shared_ptr<const ModuleInput>;

    /// The records of a setting, in the order they were set
    template<typename T>
    using record_list = std::vector<std::pair<Source, T>>;

    /** @brief Makes the state of a module with only the developer's settings.
     *
     *  @param[in] base The implementation of the module.
     *
     *  @throw std::invalid_argument if @p base is null. Strong throw
     *                               guarantee.
     *  @throw std::bad_alloc if there is a problem allocating the state.
     *                        Strong throw guarantee.
     */
    explicit ModuleGraphPIMPL(base_pointer base);

    /** @brief Copies the records of @p other.
     *
     *  The inputs of the copy refer to the shared records, so no values are
     *  copied.
     *
     *  @param[in] other The state to copy.
     *
     *  @throw std::bad_alloc if there is a problem allocating the copy. Strong
     *                        throw guarantee.
     */
    ModuleGraphPIMPL(const ModuleGraphPIMPL& other);

    /** @brief Sets input @p key to @p input, with source @p source.
     *
     *  @param[in] key The key of the input.
     *  @param[in] input The input, with its new value. It must have the type
     *                   and checks of the module's input, *e.g.*, be made by
     *                   changing the value of a copy of it.
     *  @param[in] source Who set the value. It replaces the value that
     *                    @p source set before, if any.
     *
     *  @throw std::out_of_range if the module has no input @p key. Strong
     *                           throw guarantee.
     *  @throw std::bad_alloc if there is a problem storing the value. Strong
     *                        throw guarantee.
     */
    void change_input(const type::key& key, ModuleInput input, Source source);

    /** @brief Binds submodule @p key to @p submod, with source @p source.
     *
     *  @param[in] key The key of the submodule.
     *  @param[in] submod The module to bind.
     *  @param[in] source Who made the binding. It replaces the binding that
     *                    @p source made before, if any.
     *
     *  @throw std::out_of_range if the module has no submodule @p key. Strong
     *                           throw guarantee.
     *  @throw std::runtime_error if @p submod does not satisfy the property
     *                            type of the submodule. Strong throw
     *                            guarantee.
     */
    void change_submod(const type::key& key, module_pointer submod,
                       Source source);

    /** @brief Sets the memoization flag to @p on, with source @p source.
     *
     *  @param[in] on Whether the module memoizes.
     *  @param[in] source Who set the flag. It replaces the value that
     *                    @p source set before, if any.
     *
     *  @throw std::bad_alloc if there is a problem storing the value. Strong
     *                        throw guarantee.
     */
    void set_memoization(bool on, Source source);

    /** @brief Records @p to as the source of every value @p from set.
     *
     *  Used when a plugin is named after it has changed its modules.
     *
     *  @param[in] from The source to replace.
     *  @param[in] to The source to replace it with.
     *
     *  @throw None No throw guarantee.
     */
    void rename_source(const Source& from, const Source& to) noexcept;

    /// See ModuleGraph::input
    ModuleGraph::input_setting input(const type::key& key) const;

    /// See ModuleGraph::submod
    ModuleGraph::submod_setting submod(const type::key& key) const;

    /// See ModuleGraph::memoization
    ModuleGraph::memoization_setting memoization() const;

    /// See ModuleGraph::operator==
    bool operator==(const ModuleGraphPIMPL& rhs) const;

    /// The implementation of the module, which holds the developer's settings
    base_pointer m_base;

    /// The value of each input
    type::input_map m_inputs;

    /// The binding of each submodule
    type::submodule_map m_submods;

    /// Whether the module memoizes
    bool m_memoizes = true;

private:
    /// Refers @p key in m_inputs to the value which wins
    void sync_input_(const type::key& key);

    /// The records of each input
    utilities::CaseInsensitiveMap<record_list<input_pointer>> m_input_records_;

    /// The records of each submodule
    utilities::CaseInsensitiveMap<record_list<module_pointer>>
      m_submod_records_;

    /// The records of the memoization flag
    record_list<bool> m_memoization_records_;
};

} // namespace pluginplay::detail_
