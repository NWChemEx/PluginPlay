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
#include <pluginplay/call_graph/address.hpp>
#include <pluginplay/call_graph/module_graph.hpp>
#include <pluginplay/module/module_class.hpp>
#include <string>
#include <utility>
#include <vector>

namespace pluginplay {
namespace detail_ {
class CallGraphPIMPL;
} // namespace detail_

/** @brief The settings of one calculation, resolved and ready to run.
 *
 *  A CallGraph is made by resolving a module, *e.g.*, with
 *  ModuleManager::resolve. Resolving follows the submodule bindings of the
 *  module, recursively, and makes one *node* for each module it reaches. A
 *  module bound to several submodules is one node, so sharing is preserved.
 *  Each node copies the settings of its module, with their sources; the values
 *  are shared, not copied. The modules resolved are not changed by anything
 *  done to the CallGraph.
 *
 *  Resolving also applies the requests of the drivers in the call graph (see
 *  DriverBase). A driver's requests apply only below it: when a driver runs,
 *  the modules below it run with its requests, and the same modules elsewhere
 *  run without them. Requests are recorded with the source Source::driver,
 *  named by the path of the driver. When drivers are nested, the outermost
 *  driver's request wins. The modules a driver may bind, *e.g.*, in a branch
 *  that is not taken, are resolved too, so changing an input of a driver
 *  switches its branches at once.
 *
 *  The settings of a CallGraph are the inputs of its nodes that are not inputs
 *  of a property type the node's module satisfies. They are named by
 *  addresses (see Address). A setting is *linked* if a driver sets it wherever
 *  its node runs, and *free* otherwise; settings lists the free ones, and an
 *  address is matched against the free settings first. Settings changed
 *  through the CallGraph are recorded with the source Source::call_graph(),
 *  which wins over every other source, including drivers. Submodule bindings
 *  can be read, but not changed: they are changed before resolving.
 *
 *  Running a CallGraph locks it. Locking locks one Module for each node and
 *  enclosing drivers (the *materialized* modules), whose submodules are bound
 *  to the materialized modules of the node's children. Those modules are what
 *  runs, so modules run as they always have. A locked CallGraph can not be
 *  changed; unlocked_copy makes a copy that can.
 */
class CallGraph {
public:
    /// Type of the addresses of settings and nodes
    using address_type = Address;

    /// Type of a list of names of settings or nodes
    using name_list = std::vector<std::string>;

    /// Type of the view of an input
    using input_setting = ModuleGraph::input_setting;

    /// Type of the view of a submodule binding
    using submod_setting = ModuleGraph::submod_setting;

    /// Type of the view of a memoization flag
    using memoization_setting = ModuleGraph::memoization_setting;

    /// Type of the PIMPL
    using pimpl_type = detail_::CallGraphPIMPL;

    /// How the PIMPL is held
    using pimpl_pointer = std::unique_ptr<pimpl_type>;

    /** @brief Resolves the call graph of @p root.
     *
     *  @param[in] root The module to resolve.
     *
     *  @throw std::runtime_error if @p root has no implementation, is not
     *                            ready to run (other than the inputs of its
     *                            property types), or has a cycle in its call
     *                            graph, or if a driver's required request has
     *                            no effect, or a driver is not in a
     *                            ModuleManager but names modules by key.
     *                            Strong throw guarantee.
     *  @throw std::out_of_range if a driver's request names a module, or a
     *                           field of a module, which does not exist.
     *                           Strong throw guarantee.
     *  @throw std::invalid_argument if a driver's request names an ambiguous
     *                               key, sets a value of the wrong type, or
     *                               sets a target another of its requests
     *                               sets. Strong throw guarantee.
     *  @throw std::bad_alloc if there is a problem copying the settings.
     *                        Strong throw guarantee.
     */
    explicit CallGraph(const Module& root);

    /** @brief Makes a deep copy of @p other.
     *
     *  The copy has the same settings, and the same lockedness, as @p other.
     *  Changing one does not change the other.
     *
     *  @param[in] other The CallGraph to copy.
     *
     *  @throw std::bad_alloc if there is a problem copying. Strong throw
     *                        guarantee.
     */
    CallGraph(const CallGraph& other);

    /// Takes the state of @p other. No throw guarantee.
    CallGraph(CallGraph&& other) noexcept;

    /// Sets *this to a deep copy of @p rhs. Strong throw guarantee.
    CallGraph& operator=(const CallGraph& rhs);

    /// Takes the state of @p rhs. No throw guarantee.
    CallGraph& operator=(CallGraph&& rhs) noexcept;

    /// Standard dtor. No throw guarantee.
    ~CallGraph() noexcept;

    // -------------------------------------------------------------------------
    // -- Settings
    // -------------------------------------------------------------------------

    /** @brief The names of the settings of *this.
     *
     *  Each setting is named by its shortest unique address, *e.g.*,
     *  `"Max iterations"` or `"J builder/Threshold"`. Settings are listed
     *  from the root down, each node once.
     *
     *  @return The names of the settings.
     *
     *  @throw std::bad_alloc if there is a problem allocating the names.
     *                        Strong throw guarantee.
     */
    name_list settings() const;

    /** @brief The value of the input at @p address, with its sources.
     *
     *  @param[in] address The address of the input.
     *
     *  @return The view of the input's values, highest precedence first.
     *
     *  @throw std::out_of_range if @p address matches no setting. Strong
     *                           throw guarantee.
     *  @throw std::invalid_argument if @p address matches several settings.
     *                               The message names each of them. Strong
     *                               throw guarantee.
     */
    input_setting input(const address_type& address) const;

    /** @brief The binding of the submodule at @p address, with its sources.
     *
     *  @param[in] address The address of the submodule, *e.g.*,
     *                     `"Fock builder/J builder"`.
     *
     *  @return The view of the submodule's bindings, highest precedence
     *          first. The bound modules are the modules that were resolved.
     *
     *  @throw std::out_of_range if @p address matches no submodule. Strong
     *                           throw guarantee.
     *  @throw std::invalid_argument if @p address matches several
     *                               submodules. Strong throw guarantee.
     */
    submod_setting submod(const address_type& address) const;

    /** @brief The memoization flag of the node at @p address.
     *
     *  @param[in] address The address of the node. Defaults to the root.
     *
     *  @return The view of the flag's values, highest precedence first.
     *
     *  @throw std::out_of_range if @p address matches no node. Strong throw
     *                           guarantee.
     *  @throw std::invalid_argument if @p address matches several nodes.
     *                               Strong throw guarantee.
     */
    memoization_setting memoization(const address_type& address = {}) const;

    /** @brief The settings which have no effect.
     *
     *  A driver's request has no effect if its target is not below the
     *  driver, or if another setting overrides it, *e.g.*, the user's, or an
     *  enclosing driver's. An input a driver forwards only in branches that
     *  are not taken has no effect if the user changed it. Such settings are
     *  also logged as warnings when *this is locked.
     *
     *  @return One message per setting with no effect.
     *
     *  @throw std::bad_alloc if there is a problem copying the messages.
     *                        Strong throw guarantee.
     */
    name_list inactive_settings() const;

    /** @brief Sets the input at @p address to @p value.
     *
     *  The address is resolved when this function is called, so an address
     *  that matches no setting, or several, throws at once. The value is
     *  recorded with the source Source::call_graph(). The requests of the
     *  drivers are applied again, so changing an input of a driver switches
     *  its branches at once.
     *
     *  @tparam T The type of @p value. Must be convertible to the type of the
     *            input.
     *
     *  @param[in] address The address of the input.
     *  @param[in] value The new value.
     *
     *  @throw std::runtime_error if *this is locked. Strong throw guarantee.
     *  @throw std::out_of_range if @p address matches no setting. Strong
     *                           throw guarantee.
     *  @throw std::invalid_argument if @p address matches several settings,
     *                               or @p value fails the input's checks.
     *                               Strong throw guarantee.
     *  @throw ??? if applying the requests of the drivers throws, see
     *             CallGraph(const Module&). Strong throw guarantee.
     */
    template<typename T>
    void change_input(const address_type& address, T&& value);

    /** @brief Turns off memoization for the node at @p address.
     *
     *  @param[in] address The address of the node. Defaults to the root.
     *
     *  @throw std::runtime_error if *this is locked. Strong throw guarantee.
     *  @throw std::out_of_range if @p address matches no node. Strong throw
     *                           guarantee.
     *  @throw std::invalid_argument if @p address matches several nodes.
     *                               Strong throw guarantee.
     */
    void turn_off_memoization(const address_type& address = {});

    /// Turns on memoization for the node at @p address, see
    /// turn_off_memoization
    void turn_on_memoization(const address_type& address = {});

    /** @brief Gives one place its own copy of a shared node.
     *
     *  Addresses name nodes, not places, so changing a setting of a node that
     *  is bound to several submodules changes it for all of them. Splitting
     *  the submodule at @p address binds it to a copy of its node, with the
     *  same settings and sources. The copy's children are still shared. If no
     *  other submodule is bound to the node, nothing is done.
     *
     *  @param[in] address The address of the submodule, *e.g.*,
     *                     `"/Guess/Fock builder"`.
     *
     *  @throw std::runtime_error if *this is locked. Strong throw guarantee.
     *  @throw std::out_of_range if @p address matches no submodule. Strong
     *                           throw guarantee.
     *  @throw std::invalid_argument if @p address matches several
     *                               submodules. Strong throw guarantee.
     */
    void split(const address_type& address);

    // -------------------------------------------------------------------------
    // -- Structure
    // -------------------------------------------------------------------------

    /** @brief The names of the nodes of *this.
     *
     *  The root is named `"/"`, and every other node by its shortest unique
     *  address. Nodes are listed from the root down.
     *
     *  @return The names of the nodes.
     *
     *  @throw std::bad_alloc if there is a problem allocating the names.
     *                        Strong throw guarantee.
     */
    name_list nodes() const;

    // -------------------------------------------------------------------------
    // -- Locking and running
    // -------------------------------------------------------------------------

    /** @brief Locks *this, so it can be run.
     *
     *  Makes the materialized module of each node. Does nothing if *this is
     *  already locked.
     *
     *  @throw std::runtime_error if the root is not ready to run. Strong throw
     *                            guarantee.
     *  @throw std::bad_alloc if there is a problem making the modules. Strong
     *                        throw guarantee.
     */
    void lock();

    /// Is *this locked? No throw guarantee.
    bool locked() const noexcept;

    /** @brief An unlocked copy of *this, with the same settings.
     *
     *  Results are memoized by the state they were computed with, so running
     *  the copy reuses every result whose state did not change.
     *
     *  @return The copy.
     *
     *  @throw std::bad_alloc if there is a problem copying. Strong throw
     *                        guarantee.
     */
    CallGraph unlocked_copy() const;

    /** @brief The module materialized for the root.
     *
     *  Locks *this first, if it is not locked. Running the returned module
     *  runs *this.
     *
     *  @return The materialized module of the root.
     *
     *  @throw ??? Throws if lock throws. Same guarantee.
     */
    Module& root_module();

    /** @brief Runs *this as the property type @p PropertyType.
     *
     *  Locks *this first, if it is not locked.
     *
     *  @tparam PropertyType The property type to run the root as.
     *  @tparam Args The types of the inputs of @p PropertyType.
     *
     *  @param[in] args The inputs of @p PropertyType.
     *
     *  @return The results of @p PropertyType.
     *
     *  @throw ??? Throws if lock throws, or if the run throws (see
     *             Module::run_as).
     */
    template<typename PropertyType, typename... Args>
    auto run_as(Args&&... args) {
        return root_module().template run_as<PropertyType>(
          std::forward<Args>(args)...);
    }

    /** @brief Runs *this with the inputs @p inputs.
     *
     *  Locks *this first, if it is not locked.
     *
     *  @param[in] inputs Values for inputs of the root, *e.g.*, the inputs of
     *                    a property type.
     *
     *  @return All of the results of the root.
     *
     *  @throw ??? Throws if lock throws, or if the run throws (see
     *             Module::run).
     */
    type::result_map run(type::input_map inputs = {});

    /** @brief Timing data of the last run of *this.
     *
     *  @return The timing data of the materialized modules, see
     *          Module::profile_info. Empty if *this is not locked.
     *
     *  @throw std::bad_alloc if there is a problem allocating the string.
     *                        Strong throw guarantee.
     */
    std::string profile_info() const;

private:
    /// The module of the node holding the input at @p address, and its key
    std::pair<Module*, type::key> find_input_(const address_type& address);

    /// Applies the drivers' requests again, restoring @p changed on failure
    void replan_(Module& changed, const Module& saved);

    /// The state of *this
    pimpl_pointer m_pimpl_;
};

// -----------------------------------------------------------------------------
// -- Inline implementations
// -----------------------------------------------------------------------------

template<typename T>
void CallGraph::change_input(const address_type& address, T&& value) {
    auto [mod, key] = find_input_(address);
    Module saved(*mod);
    mod->change_input_(key, std::forward<T>(value), Source::call_graph());
    replan_(*mod, saved);
}

} // namespace pluginplay
