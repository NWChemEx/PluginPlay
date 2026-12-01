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
#include <pluginplay/call_graph/setting.hpp>
#include <pluginplay/call_graph/source.hpp>
#include <pluginplay/types.hpp>

namespace pluginplay {
class Module;
class ModuleBase;

namespace detail_ {
class ModuleGraphPIMPL;
class ModulePIMPL;
} // namespace detail_

/** @brief The settings of a module, and links to the modules below it.
 *
 *  The developer of a module sets its defaults in the module's constructor,
 *  and those are held by the ModuleBase. Everyone else's settings are held by
 *  the module's ModuleGraph, with who set them (see Source):
 *
 *  - the values of the inputs;
 *  - the submodule bindings, *i.e.*, the module each submodule is bound to;
 *    and
 *  - the memoization flag.
 *
 *  A submodule binding links to the module it binds, rather than copying it,
 *  so the ModuleGraph of a module, followed through its submodule bindings,
 *  describes everything that runs when the module runs.
 *
 *  The values of a setting from different sources are all kept. The value of
 *  the setting is the value from the source with the highest precedence.
 *  Settings are changed through the Module the ModuleGraph belongs to, *e.g.*,
 *  with Module::change_input, which records the user as the source, or through
 *  a plugin's ModuleMap, which records the plugin.
 *
 *  Copying a ModuleGraph copies the settings of the module it belongs to, and
 *  links to the same modules below it. The values are immutable and shared,
 *  so copying does not copy them.
 */
class ModuleGraph {
public:
    /// How the developer's settings are held
    using base_pointer = std::shared_ptr<ModuleBase>;

    /// The type of the view of an input
    using input_setting = Setting<ModuleInput>;

    /// The type of the view of a submodule binding
    using submod_setting = Setting<Module>;

    /// The type of the view of the memoization flag
    using memoization_setting = Setting<bool>;

    /// The type of the PIMPL
    using pimpl_type = detail_::ModuleGraphPIMPL;

    /// How the PIMPL is held
    using pimpl_pointer = std::unique_ptr<pimpl_type>;

    /** @brief Makes the ModuleGraph of a module with only the developer's
     *         settings.
     *
     *  @param[in] base The implementation of the module, which holds the
     *                  developer's settings.
     *
     *  @throw std::invalid_argument if @p base is null. Strong throw
     *                               guarantee.
     *  @throw std::bad_alloc if there is a problem allocating the state.
     *                        Strong throw guarantee.
     */
    explicit ModuleGraph(base_pointer base);

    /** @brief Copies the settings of @p other.
     *
     *  The copy has the same values, with the same sources, and links to the
     *  same modules below it. The values themselves are shared, not copied.
     *
     *  @param[in] other The ModuleGraph to copy.
     *
     *  @throw std::bad_alloc if there is a problem allocating the copy. Strong
     *                        throw guarantee.
     */
    ModuleGraph(const ModuleGraph& other);

    /** @brief Takes the state of @p other.
     *
     *  @param[in,out] other The ModuleGraph to take the state of. After this
     *                       call it is in a valid, but unspecified, state.
     *
     *  @throw None No throw guarantee.
     */
    ModuleGraph(ModuleGraph&& other) noexcept;

    /** @brief Replaces the state of *this with a copy of @p rhs's.
     *
     *  @param[in] rhs The ModuleGraph to copy.
     *
     *  @return *this, after the assignment.
     *
     *  @throw std::bad_alloc if there is a problem allocating the copy. Strong
     *                        throw guarantee.
     */
    ModuleGraph& operator=(const ModuleGraph& rhs);

    /** @brief Replaces the state of *this with @p rhs's.
     *
     *  @param[in,out] rhs The ModuleGraph to take the state of. After this
     *                     call it is in a valid, but unspecified, state.
     *
     *  @return *this, after the assignment.
     *
     *  @throw None No throw guarantee.
     */
    ModuleGraph& operator=(ModuleGraph&& rhs) noexcept;

    /// Default no-throw destructor
    ~ModuleGraph() noexcept;

    /** @brief The values the inputs of the module run with.
     *
     *  @return Each input of the module, with the value of the source with
     *          the highest precedence.
     *
     *  @throw None No throw guarantee.
     */
    const type::input_map& inputs() const noexcept;

    /** @brief The submodules of the module, with their bindings.
     *
     *  @return Each submodule of the module, bound to the module of the source
     *          with the highest precedence, or unbound if no source bound it.
     *
     *  @throw None No throw guarantee.
     */
    const type::submodule_map& submods() const noexcept;

    /// Does the module memoize? No throw guarantee.
    bool memoizes() const noexcept;

    /** @brief The values of input @p key, and who set them.
     *
     *  The developer's default is included, if the developer set one.
     *
     *  @param[in] key The key of the input.
     *
     *  @return The values of the input, from the highest precedence to the
     *          lowest.
     *
     *  @throw std::out_of_range if the module has no input @p key. Strong
     *                           throw guarantee.
     *  @throw std::bad_alloc if there is a problem allocating the result.
     *                        Strong throw guarantee.
     */
    input_setting input(const type::key& key) const;

    /** @brief The bindings of submodule @p key, and who made them.
     *
     *  @param[in] key The key of the submodule.
     *
     *  @return The modules the submodule was bound to, from the highest
     *          precedence to the lowest. Empty if the submodule is unbound.
     *
     *  @throw std::out_of_range if the module has no submodule @p key. Strong
     *                           throw guarantee.
     *  @throw std::bad_alloc if there is a problem allocating the result.
     *                        Strong throw guarantee.
     */
    submod_setting submod(const type::key& key) const;

    /** @brief The values of the memoization flag, and who set them.
     *
     *  Modules memoize unless told otherwise, so the developer's value is
     *  always `true`.
     *
     *  @return The values of the flag, from the highest precedence to the
     *          lowest.
     *
     *  @throw std::bad_alloc if there is a problem allocating the result.
     *                        Strong throw guarantee.
     */
    memoization_setting memoization() const;

    /** @brief Do *this and @p rhs describe the same module?
     *
     *  Two ModuleGraphs are equal if their implementations are equal and they
     *  have the same inputs, submodules, and memoization flag. Who set the
     *  values is not compared.
     *
     *  @param[in] rhs The ModuleGraph to compare to.
     *
     *  @return True if *this equals @p rhs and false otherwise.
     *
     *  @throw ??? If comparing the inputs or submodules throws. Same throw
     *             guarantee.
     */
    bool operator==(const ModuleGraph& rhs) const;

    /// Is *this different from @p rhs? See operator==
    bool operator!=(const ModuleGraph& rhs) const { return !(*this == rhs); }

private:
    /// ModulePIMPL changes the settings of the ModuleGraph it holds
    friend class detail_::ModulePIMPL;

    /// The PIMPL, for ModulePIMPL
    pimpl_type& pimpl_() noexcept { return *m_pimpl_; }

    /// The PIMPL, for ModulePIMPL
    const pimpl_type& pimpl_() const noexcept { return *m_pimpl_; }

    /// The state of *this
    pimpl_pointer m_pimpl_;
};

} // namespace pluginplay
