/*
 * Copyright 2022 NWChemEx-Project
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
#include "../../call_graph/detail_/module_graph_pimpl.hpp"
#include "fingerprint_table.hpp"
#include <chrono>
#include <iomanip> // for put_time
#include <optional>
#include <pluginplay/cache/module_cache.hpp>
#include <pluginplay/cache/module_manager_cache.hpp>
#include <pluginplay/call_graph/call_graph_class.hpp>
#include <pluginplay/driver/driver_base.hpp>
#include <pluginplay/module/module_base.hpp>
#include <pluginplay/types.hpp>
#include <utilities/timer.hpp>
#include <vector>

namespace pluginplay::detail_ {

struct ModuleManagerPIMPL;

// TODO: This function doesn't belong here (move unit test too)
/** @brief Creates a string whose contents is a time stamp.
 *
 *  C++ doesn't have a great way to get a time stamp as a string. This function
 *  wraps the process of making such a string. The resulting string contains
 *  both the date and the time (to millisecond accuracy).
 *
 *  @return A std::string containing the current date and time in the format
 *          `<day>-<month>-<year> <hour>:<minute>:<second>`
 *
 *  @throw std::bad_alloc if there is insufficient memory to allocate the
 *         string. Strong throw guarantee.
 */
inline auto time_stamp() {
    using namespace std::chrono;
    const auto now    = system_clock::now();
    const auto now_tt = system_clock::to_time_t(now);
    const auto ms = duration_cast<milliseconds>(now.time_since_epoch()) % 1000;
    std::stringstream ss;
    ss << std::put_time(std::localtime(&now_tt), "%d-%m-%Y %H:%M:%S") << '.'
       << std::setfill('0') << std::setw(3) << ms.count();
    return ss.str();
}

/** @brief The class that actually contains a module's state.
 *
 *  The settings of the module, *i.e.*, its inputs, submodules, and memoization
 *  flag, are held by its ModuleGraph, with who set them. The values the
 *  ModuleGraph settles on, and not the developer's defaults in the ModuleBase,
 *  are what the module runs with. This preserves the developer's defaults
 *  while allowing plugins and users to override them. This class also holds
 *  the property types the module may be run as, its cache, and its timer.
 *
 *  As an implementation note, we choose to punt locked checks to the Module
 *  class itself. This is because this is best done in templated functions,
 *  which would prohibit us from using a PIMPL.
 *
 */
class ModulePIMPL {
public:
    /// Type used to store the developer-provided implementation
    using base_ptr = std::shared_ptr<ModuleBase>;

    /// Type of the object used to store the results computed by the module
    using cache_type = cache::ModuleCache;

    /// How we store the object used for caching
    using cache_ptr = std::shared_ptr<cache_type>;

    /// How we tell you what's preventing your module from running
    using not_set_type = utilities::CaseInsensitiveMap<std::set<type::key>>;

    /// Type of object containing RTTI of ModuleBase implementation
    using rtti_type = type::rtti;

    /// Type of the UUID
    using uuid_type = typename ModuleBase::uuid_type;

    /// Type of the submodule key to UUID map
    using submod_uuid_map = std::map<std::string, uuid_type>;

    /// Type of a pointer to the runtime the implementation uses
    using runtime_ptr = typename ModuleBase::runtime_ptr;

    /// Type of a pointer to the ModuleManager's caches
    using mm_cache_ptr = std::shared_ptr<cache::ModuleManagerCache>;

    /// Type of a pointer to the table assigning fingerprints
    using fingerprint_table_ptr = std::shared_ptr<FingerprintTable>;

    /// Type of a fingerprint
    using fingerprint_type = FingerprintTable::fingerprint_type;

    /// Type of a pointer to a module
    using module_ptr = std::shared_ptr<Module>;

    /// Type of the handle to a ModuleManager (see module_manager)
    using mm_handle = std::shared_ptr<const ModuleManagerPIMPL*>;

    /** @brief Makes a module with no implementation.
     *
     *  The ModulePIMPL instance resulting from this ctor wraps no algorithm,
     *  has no description, and is not locked. The only way to make the instance
     *  have an algorithm is to assign to it from an instance that already has
     *  an algorithm. In general working Module instances will be made by the
     *  ModuleManager and the only reason to make a Module instance without an
     *  algorithm is as a placeholder.
     *
     *  @throw none No throw guarantee.
     */
    ModulePIMPL() = default;

    /** @brief Initializing this ModulePIMPL with a deep copy of @p rhs
     *
     *  This ctor will make a deep copy of @p rhs. The resulting ModulePIMPL
     *  instance will have the same state. Of note this includes locked-ness.
     *  The CallGraph of the last run of @p rhs (see set_last_run) is not
     *  copied.
     *
     *  @param[in] rhs The instance to deep copy.
     *
     *  @throw std::bad_alloc if there is insufficient memory to copy @p rhs.
     *                        Strong throw guarantee.
     */
    ModulePIMPL(const ModulePIMPL& rhs);

    /** @brief Sets this ModulePIMPL's state to a deep copy of @p rhs
     *
     *  This function will set the current instance's state to a deep copy of
     *  @p rhs's state. The resulting ModulePIMPL have the same state as @p rhs
     *  including lockedness. Memory associated with the old state will be freed
     *  up and references will thus become invalid. The notable exception is
     *  the cache and the results in it, which will only be freed if they are
     *  not also in use elsewhere.
     *
     *  @param[in] rhs The instance to deep copy.
     *
     *  @return The current instance set to a deep copy of @p rhs.
     *
     *  @throw std::bad_alloc if there is insufficient memory to copy @p rhs.
     *                        Strong throw guarantee.
     */
    ModulePIMPL& operator=(const ModulePIMPL& rhs);

    /** @brief Initializes this ModulePIMPL with @p rhs's state
     *
     *  This ctor will take ownership of @p rhs's state. The resulting instance
     *  will have the same state, including locked-ness.
     *
     *  @param[in] rhs The instance to take the state of. After this function
     *                 call @p rhs is in a valid, but otherwise undefined state.
     *
     *  @throw none No throw guarantee.
     */
    ModulePIMPL(ModulePIMPL&& rhs) = default;

    /** @brief Sets this ModulePIMPL's state to @p rhs's state
     *
     *  This function will set the current instance's state to @p rhs's state.
     *  The resulting ModulePIMPL have the same state as @p rhs
     *  including lockedness. Memory associated with the old state will be freed
     *  up and references will thus become invalid. The notable exception is
     *  the cache and the results in it, which will only be freed if they are
     *  not also in use elsewhere.
     *
     *  @param[in] rhs The instance to take the state of. After this operation
     *                 @p rhs is in a valid, but otherwise undefined state.
     *
     *  @return The current instance, now with @p rhs's state.
     *
     *  @throw none No throw guarantee.
     */
    ModulePIMPL& operator=(ModulePIMPL&& rhs) = default;

    /** @brief Makes a ModulePIMPL that wraps the provided algorithm
     *
     *  This is the main useful ctor for the ModulePIMPL class. It take a
     *  pointer to a ModuleBase instance (which is guaranteed to have a
     *  algorithm inside it) and optionally the cache that should be used for
     *  memoization.
     *
     * @param[in] base The ModulBase instance this PIMPL is wrapping. The state
     *                 (inputs, results, etc.) of the module will stem from this
     *                 instance.
     * @param[in] cache The object to use for memoization. Default is a nullptr.
     *
     * @throw std::bad_alloc if there is insufficient memory to copy the
     *                       developer's default state. Strong throw guarantee.
     */
    explicit ModulePIMPL(base_ptr base, cache_ptr cache = cache_ptr{});

    /** @brief Frees up the state bound to this module.
     *
     *  After this call the cache and results may still persist depending on
     *  whether or not their reference counts went to zero upon deletion. Of
     *  note the ModuleManager usually holds a shared_ptr to the cache and the
     *  cache usually holds one to the result.
     *
     *  @throw none No throw guarantee.
     */
    ~ModulePIMPL() = default;

    /** @brief Does this module contain an implementation?
     *
     *  The ModuleBase class is responsible for implementing most of this class.
     *  The ModuleManager only takes ModuleBase instances and therefore always
     *  has modules with implementations; however, we allow users to default
     *  construct (and copy/move from default constructed instances) which means
     *  it is possible for a Module to not have an implementation. This
     *  function is used to check whether or not the current module has an
     *  implementation.
     *
     *  @return True if the module has an implementation and false otherwise.
     *
     *  @throw none No throw guarantee.
     */
    bool has_module() const noexcept { return static_cast<bool>(m_base_); }

    /** @brief Did the module developer set a description for this module?
     *
     *  This function is used to determine if the developer has set the module's
     *  description.
     *
     *  @return true if the description has been set and false otherwise.
     *
     *  @throw std::runtime_error if the current module does not have an
     *                            implementation. Strong throw guarantee.
     */
    bool has_description() const;

    /** @brief Is the current module locked?
     *
     *  A locked module can not have its state modified. This avoids situations
     *  that may invalidate memoization caused by an input changing after the
     *  memoization check occurred. This function is used to determine if the
     *  current module is locked or not.
     *
     *  @return true if the module is locked and false otherwise.
     *
     *  @throw none No throw guarantee.
     */
    bool locked() const noexcept { return m_locked_; }

    /** @brief Returns a list of module state that is not "ready"
     *
     *  Calling `ready` is an easy way to determine if the module's `run` member
     *  can be called; however, if the module is not ready it can be a bit of a
     *  pain to figure out why. This function will return a map containing the
     *  reasons why the module is not ready. The keys of the map describe the
     *  part of the module that is not ready. Choices are:
     *
     *  - "Inputs" to indicate that one or more required inputs have not been
     *    set
     *  - "Submodules" to indicate that one or more submodules have not been
     *  set.
     *
     *  For inputs and submodules, the value in the map is the set of
     *  input/submodule keys corresponding to the inputs/submodules that are
     *  not set yet.
     *
     *  Note that since some inputs will be provided via the property type it is
     *  possible for the module to be ready even if all the bound inputs are
     *  not. For this reason this function takes an optional list of inputs.
     *  These inputs are assumed to be part of the property type's API and will
     *  not be included in the value returned by this function.
     *
     * @param[in] in_inputs The set of inputs provided by the property type.
     *                      Defaults to an empty map. Values are not checked for
     *                      ready-ness.
     *
     * @return A map of this module's state that is not set yet.
     *
     * @throw std::bad_alloc if there is insufficient memory to allocate the
     *                       returned object. Strong throw guarantee.
     * @throw std::runtime_error if the implementation of this module has not
     *                           been set. Strong throw guarantee.
     */
    auto not_set(const type::input_map& in_inputs = {}) const;

    /** @brief Determines if this module is ready to be run
     *
     * This function wraps `not_set` and simply asserts that no problems come
     * back.
     *
     * @param[in] inps The inputs to forward to `not_set`.
     *
     * @return True if the module is ready and false otherwise
     *
     * @throw std::runtime_error if an implementation has not been set yet.
     *                           Strong throw guarantee.
     * @throw std::bad_alloc if `not_set` has insufficient memory. Strong throw
     *                      guarantee.
     */
    bool ready(const type::input_map& inps = {}) const;

    /** @brief Locks the module and all submodules
     *
     *  A locked module can no longer have its inputs or submodules modified.
     *  This function will first lock all submodules (throwing if any of the
     *  submodules are not ready to be locked) and then lock the current module.
     *  Unlike the calls to the submodules, which know the type that the
     *  module will be run as
     *
     *  @throws std;:runtime_error if a submodule is not ready. Strong throw
     *                             guarantee.
     */
    void lock();

    /** @brief  Unlocks the module
     *
     *  This will not unlock the submodules because we can not do that safely.
     *  This function is only used internally within the Module class. Users are
     *  not allowed to unlock modules.
     *
     *  @throw None No throw guarantee.
     */
    void unlock() noexcept;

    /** @brief Returns the set of results computed by this module.
     *
     *  A module's results are the union of the results of each property type
     *  it satisfies as well as any additional results the developer specified.
     *  This set can not change once the developer has established it since
     *  adding an additional result requires modifying the algorithm to return
     *  an additional result. This is why we do not allow the user to modify
     *  the result fields. This function will return the set of results that a
     *  module can compute. The resulting set will not contain any results, but
     *  simply serves as a list of what will be computed.
     *
     *  @return  The set of results that this module can compute.
     *
     *  @throw std::runtime_error if no implementation has been set. Strong
     *                            throw guarantee.
     */
    const auto& results() const;

    /** @brief Returns the inputs bound to this module in a read-only state.
     *
     *  The inputs bound to a module are the union of those specified by the
     *  developer and any additional bound values set by plugins and users.
     *  Inputs are changed with change_input, which records who changed them.
     *
     * @return The set of inputs bound to this module.
     *
     * @throw std::runtime_error if the implementation of this module has not
     *                           been set. Strong throw guarantee.
     */
    auto& inputs() const;

    /** @brief Returns the submodules bound to this module in a read/write
     *        state.
     *
     *  The submodules bound to a module are the union of those specified by the
     *  developer and any additional bound values set by plugins and users.
     *  Submodules are bound with change_submod, which records who bound them.
     *  The read/write state is for giving the bound modules a runtime and
     *  caches, not for binding them.
     *
     * @return The set of submodule requests bound to this module.
     *
     * @throw std::runtime_error if the implementation of this module has not
     *                           been set. Strong throw guarantee.
     */
    auto& submods();

    /** @brief Returns the submodules bound to this module in a read-only state
     *
     *  The submodules bound to a module are the union of those specified by the
     *  developer and any additional bound values set by the user. This function
     *  returns those submodule requests in a read-only state.
     *
     * @return The set of submodule requests bound to this module.
     *
     * @throw std::runtime_error if the implementation of this module has not
     *                           been set. Strong throw guarantee.
     */
    auto& submods() const;

    /** @brief Sets input @p key to @p input, recording @p source.
     *
     *  @param[in] key The key of the input.
     *  @param[in] input The input with its new value, *e.g.*, a copy of the
     *                   current input whose value was changed.
     *  @param[in] source Who set the value.
     *
     *  @throw std::runtime_error if the module has no implementation. Strong
     *                            throw guarantee.
     *  @throw std::out_of_range if the module has no input @p key. Strong
     *                           throw guarantee.
     */
    void change_input(const type::key& key, ModuleInput input, Source source);

    /** @brief Binds submodule @p key to @p submod, recording @p source.
     *
     *  @param[in] key The key of the submodule.
     *  @param[in] submod The module to bind.
     *  @param[in] source Who bound the module.
     *
     *  @throw std::runtime_error if the module has no implementation, or if
     *                            @p submod does not satisfy the property type
     *                            of the submodule. Strong throw guarantee.
     *  @throw std::out_of_range if the module has no submodule @p key. Strong
     *                           throw guarantee.
     */
    void change_submod(const type::key& key, module_ptr submod, Source source);

    /** @brief Binds submodule @p key to @p submod without recording it.
     *
     *  Used to bind the submodules of a module materialized for a CallGraph
     *  node to the modules materialized for its children. The records of the
     *  binding are not changed, so they still name the modules that were
     *  resolved.
     *
     *  @param[in] key The key of the submodule.
     *  @param[in] submod The materialized module to bind.
     *
     *  @throw std::out_of_range if *this has no submodule @p key. Strong
     *                           throw guarantee.
     *  @throw std::runtime_error if @p submod does not satisfy the property
     *                            type of the submodule. Strong throw
     *                            guarantee.
     */
    void bind_materialized(const type::key& key, module_ptr submod);

    /** @brief Keeps the CallGraph of the last run of *this.
     *
     *  A module that is not locked runs through a temporary CallGraph (see
     *  Module::run). Keeping it lets profile_info report the timing of the
     *  run.
     *
     *  @param[in] call_graph The CallGraph the module was last run with.
     *
     *  @throw None No throw guarantee.
     */
    void set_last_run(std::shared_ptr<const CallGraph> call_graph) noexcept {
        m_last_run_ = std::move(call_graph);
    }

    /** @brief The ModuleGraph holding the settings of the module.
     *
     *  @return The ModuleGraph of the module.
     *
     *  @throw std::runtime_error if the module has no implementation. Strong
     *                            throw guarantee.
     */
    const ModuleGraph& graph() const;

    /** @brief Records @p to as the source of every setting @p from set.
     *
     *  @param[in] from The source to replace.
     *  @param[in] to The source to replace it with.
     *
     *  @throw None No throw guarantee.
     */
    void rename_source(const Source& from, const Source& to) noexcept;

    /** @brief Returns the set of property types that this module can be run
     *         as in a read/write state.
     *
     *  The pluginplay will not implicitly convert a module. This function
     * returns the list of property types that the pluginplay is allowed to
     * convert the module to. The final list is the union of the property types
     * whitelisted by the developer and those whitelisted by the user.
     *
     * @return The set of property types that this module satisfies.
     *
     * @throw std::runtime_error if this PIMPL does not have an implementation.
     *                           Strong throw guarantee.
     */
    auto& property_types();

    /** @brief Returns the set of property types that this module can be run
     *         as in a read-only state.
     *
     *  The pluginplay will not implicitly convert a module. This function
     * returns the list of property types that the pluginplay is allowed to
     * convert the module to. The final list is the union of the property types
     * whitelisted by the developer and those whitelisted by the user.
     *
     * @return The set of property types that this module satisfies.
     *
     * @throw std::runtime_error if this PIMPL does not have an implementation.
     *                           Strong throw guarantee.
     */
    auto& property_types() const;

    /** @brief Returns the set of Python-only property types (by name) that
     *         this module can be run as, in a read/write state.
     *
     *  @return The set of Python-only property type names that this module
     *          satisfies.
     *
     * @throw std::runtime_error if this PIMPL does not have an implementation.
     *                           Strong throw guarantee.
     */
    auto& python_property_types();

    /** @brief Returns the set of Python-only property types (by name) that
     *         this module can be run as, in a read-only state.
     *
     *  @return The set of Python-only property type names that this module
     *          satisfies.
     *
     * @throw std::runtime_error if this PIMPL does not have an implementation.
     *                           Strong throw guarantee.
     */
    auto& python_property_types() const;

    /** @brief Returns the human-readable description provided by the developer
     *
     *  Developers are encouraged to provide human-readable descriptions of what
     *  their modules do. This description will be used as documentation. If
     *  the developer set a description then this function can be used to
     *  retrieve it.
     *
     *  @return The description that the developer set.
     *
     *  @throw std::runtime_error if this module does not have an
     *                            implementation. Strong throw guarantee.
     *  @throw std::bad_optional_access if the description was not set. Strong
     *                                  throw guarantee.
     *
     */
    auto& description() const;

    /** @brief Returns a list of things to cite if you use the module.
     *
     *  We intend for most of the modules that are used with the pluginplay to
     * be developed in an academic context. In those setting it's important to
     *  make sure credit is given where credit is due. This function will return
     *  a list of literature refrences that should be cited if you use this
     *  module.
     *
     *  @return A list of citations.
     *
     *  @throw std::runtime_error if this module does not have an implementation
     *                            set. Strong throw guarantee.
     */
    auto& citations() const;

    /** @brief Returns timing data for this module and all submodules.
     *
     *  Each time the run member is called the time for the call (including all
     *  pluginplay overhead) is recorded. This also occurs for all calls to
     * submodules' run members. This function creates a formatted string with
     * this module's timing data, including the breakdown in terms of submodule
     * calls. If *this was last run through a CallGraph (see set_last_run),
     * the timing data are that CallGraph's.
     *
     *  @return All timing data collected for this module and its submodules as
     *          a formatted string.
     *
     *  @throw std::bad_alloc if there's insufficient memory to allocate the
     *         return. Strong throw guarantee.
     */
    std::string profile_info() const;

    /** @brief Checks whether the result of a call is cached.
     *
     *  This function will memoize the provided inputs and determine if the
     *  cache holds the result of calling this module. If this object does not
     *  have a cache then the result is falsed.
     *
     *  @param[in] in_inputs The inputs to use in the memoization
     *
     *  @return True if the cache has the value and false otherwise.
     */
    bool is_cached(const type::input_map& in_inputs);

    /** @brief Associates *this with a ModuleManager's runtime and caches.
     *
     *  Modules are created without a runtime, UUID, or caches. When a
     *  ModuleManager takes ownership of a module, it calls this function to
     *  give the module the ModuleManager's runtime and caches. The
     *  implementation is given a UUID if it does not already have one, and its
     *  user cache is the one associated with that UUID. Implementations shared
     *  by more than one module (*e.g.*, copies of a module) thus share a UUID
     *  and a user cache.
     *
     *  @param[in] runtime The runtime the implementation should use.
     *  @param[in] caches The ModuleManager's caches. If null, *this is not
     *                    given caches.
     *  @param[in] cache_key The key of the module cache *this should use.
     *  @param[in] fingerprints The table *this assigns fingerprints with. If
     *                          null, *this keeps its current table.
     *  @param[in] mm The handle to the ModuleManager (see module_manager). If
     *                null, *this keeps its current handle.
     *
     *  @throw std::runtime_error if *this does not have an implementation.
     *                            Strong throw guarantee.
     *  @throw std::bad_alloc if there is a problem allocating a cache. Weak
     *                        throw guarantee.
     */
    void attach(runtime_ptr runtime, const mm_cache_ptr& caches,
                const type::key& cache_key,
                fingerprint_table_ptr fingerprints = {}, mm_handle mm = {});

    /** @brief Resets cache.
     *
     *  This function will reset cache.
     *
     *  @warning This will result in losing all the data
     *  (for all instances of this module) stored in the cache.
     *
     */
    void reset_cache();

    /** @brief Resets the implementation internal cache.
     *
     *  @throw std::runtime_error if this module does not have an implementation
     *                            set. Strong throw guarantee.
     */
    void reset_internal_cache();

    /** @brief Is the module memoizable?
     *
     *  Some modules (lambda_modules or modules that have nondetermenistic
     *  results) should not be memoized.
     *
     *  @return true if the module is memoizable, false otherwise.
     *
     *  @warning If the module doesn't have a cache, results will not be cached
     *  even if `is_memoizable` is true .
     *
     *  @throw std::runtime_error if the current module does not have an
     *                            implementation. Strong throw guarantee.
     */
    bool is_memoizable() const;

    /** @brief Turns off memoization for this module
     *
     *  This function will disable memoization for this module. Note that
     *  memoization is on for all modules except lambda_modules by default.
     *
     *  @param[in] source Who turned memoization off. Defaults to the user.
     *
     *  @throw std::runtime_error if the current module does not have an
     *                            implementation. Strong throw guarantee.
     */
    void turn_off_memoization(Source source = Source::user());

    /** @brief Turns on memoization for this module
     *
     *  @warning If the module doesn't have a cache, results will not be cached
     *  even if this function is called and `is_memoizable` is true .
     *
     *  @param[in] source Who turned memoization on. Defaults to the user.
     *
     *  @throw std::runtime_error if the current module does not have an
     *                            implementation. Strong throw guarantee.
     */
    void turn_on_memoization(Source source = Source::user());

    /** @brief Actually runs the module
     *
     *  This is the function with all of the pluginplay magic. Ultimately it
     * will call the run function of the wrapped ModuleBase instance, but before
     * it does that it ensures the module is ready to run, locks it, and checks
     * the cache for the result. If the result is not found in the cache it
     * finally calls the wrapped instance. After the call the result will be
     * cached and returned.
     *
     * @param[in] ps The input parameters set by the user.
     *
     * @return Whatever the module returns.
     *
     * @throw std::runtime_error if the module does not have an implementation,
     *                           the provided inputs are not ready, or if the
     *                           module is not ready. Strong throw
     *                           guarantee.
     * @throw ??? If the module throws.
     */
    auto run(type::input_map ps);

    /** @brief Compares two ModulePIMPL instances for equality
     *
     * Two modules are equivalent if they contain the same algorithm (determined
     * by comparing the `base` member), they have the same bound inputs, the
     * same bound set of submodules, the same lockedness, and satisfy the same
     * property types.
     *
     * @param[in] rhs The instance to compare against
     *
     * @return True if the instances are equal and false otherwise.
     *
     * @throws ??? If the base comparison throws or if any of the input
     *         comparisons throw. Same guarantee.
     */
    bool operator==(const ModulePIMPL& rhs) const;

    /** @brief Determines if two ModulePIMPL instances are different
     *
     * Two modules are equivalent if they contain the same algorithm (determined
     * by comparing the `base` member), they have the same bound inputs, the
     * same bound set of submodules, the same lockedness, and satisfy the same
     * property types.
     *
     * @param[in] rhs The instance to compare against.
     *
     * @return False if the instances are equal and false otherwise.
     *
     * @throws ??? If the base comparison throws or if any of the input
     *         comparisons throw. Same guarantee.
     */
    bool operator!=(const ModulePIMPL& rhs) const { return !((*this) == rhs); }

    /** @brief Returns the RTTI of the class implementing the Module.
     *
     *  The ModuleManager uses the RTTI as a unique way to refer to the module's
     *  implementation. This function allows access to the RTTI through the
     *  PIMPL.
     *
     *  @return The RTTI of the implementation.
     *
     *  @throw std::runtime_error if the ModulePIMPL does not have an
     *                            implementation. Strong throw guarantee.
     */
    rtti_type type() const;

    /** @brief Returns the UUID assigned to the underlying algorithm.
     *
     *  When ModuleBase instances are added to the ModuleManager they are
     *  assigned UUIDs. This method allows you to retrieve the UUID the module
     *  was assigned.
     *
     *  @return The UUID assigned to the wrapped implementation. An empty string
     *          is returned if the wrapped implementation was not assigned a
     *          UUID.
     *
     *  @throws std::runtime_error if the ModulePIMPL does not have an
     *                             implementation. Strong throw guarantee.
     */
    uuid_type uuid() const;

    submod_uuid_map submod_uuids() const;

    // -------------------------------------------------------------------------
    // -- Drivers
    // -------------------------------------------------------------------------

    /** @brief Is *this a driver?
     *
     *  @return True if the implementation derives from DriverBase and false
     *          otherwise.
     *
     *  @throw std::runtime_error if *this does not have an implementation.
     *                            Strong throw guarantee.
     */
    bool is_driver() const;

    /// The developer's request, empty for modules which are not drivers
    const CallGraphRequest& developer_request() const;

    /// The keys of the inputs of the property types the module satisfies
    const auto& property_type_inputs() const {
        assert_mod_();
        return m_base_->property_type_inputs();
    }

    /// The inputs as the developer declared them, before the user's changes
    const type::input_map& default_inputs() const {
        assert_mod_();
        return m_base_->inputs();
    }

    /// Does *this memoize, regardless of the modules below it?
    bool memoizes() const {
        assert_mod_();
        return graph_().m_memoizes;
    }

    /** @brief The ModuleManager *this belongs to.
     *
     *  Drivers name modules by key, so resolving a driver looks the keys up in
     *  its ModuleManager. A module holds a handle to its ModuleManager, which
     *  is reset when the ModuleManager is destroyed.
     *
     *  @return The ModuleManager, or null if *this was not given one, or if it
     *          was destroyed.
     *
     *  @throw None No throw guarantee.
     */
    const ModuleManagerPIMPL* module_manager() const noexcept {
        return m_mm_ ? *m_mm_ : nullptr;
    }

    /** @brief Identifies the state of *this and of everything below it.
     *
     *  Two modules have the same fingerprint exactly when they, and the
     *  modules below them, would run with the same state, i.e., the same
     *  implementation, bound inputs, memoization setting, and modules below
     *  them. Fingerprints replace the UUIDs of the submodules in memoization
     *  keys. The fingerprint is stored once *this, and everything below it,
     *  is locked.
     *
     *  @return The fingerprint of *this.
     *
     *  @throw std::runtime_error if *this does not have an implementation.
     *                            Strong throw guarantee.
     */
    fingerprint_type fingerprint() const;

    /** @brief The table *this assigns fingerprints with.
     *
     *  A module given no table by a ModuleManager makes its own the first
     *  time it needs one. Copies of a module share its table, so a table is
     *  made before a module is copied for a CallGraph: copies with the same
     *  state then get the same fingerprint, and share memoized results.
     *
     *  @return The table, made if *this did not have one.
     *
     *  @throw std::bad_alloc if there is a problem making the table. Strong
     *                        throw guarantee.
     */
    const fingerprint_table_ptr& fingerprint_table() const {
        if(!m_fingerprints_)
            m_fingerprints_ = std::make_shared<FingerprintTable>();
        return m_fingerprints_;
    }

private:
    /// Computes the fingerprint, and whether it can be stored
    fingerprint_type fingerprint_(bool& is_final) const;

    /** @brief Code factorization for merging two sets of inputs.
     *
     *  There are a couple scenarios where this class needs to merge inputs,
     *  such as when we are trying to determine if a particular set of inputs
     *  leads to a memoized result. This function factors the merging out into
     *  the present function.
     *
     *  @param[in] in_inputs The set of inputs to merge with this instance's
     *                       bound inputs.
     *
     *  @return The union of the inputs bound to this module and @p in_inputs.
     *
     *  @throw std::bad_alloc if there is insufficient memory to merge the two
     *                        sets of inputs. Strong throw guarantee.
     */
    type::input_map merge_inputs_(type::input_map in_inputs) const;

    /** @brief Makes the key the results of a run are memoized with.
     *
     *  The key is @p inputs plus the fingerprints of the modules bound to the
     *  submodules. N.B. fingerprinting copies the inputs bound below *this
     *  into the ModuleManager's FingerprintTable, which keeps them, so it is
     *  only done for modules which memoize.
     *
     *  @param[in] inputs The inputs of the run, merged with the bound inputs.
     *
     *  @return The key the results of the run are memoized with.
     *
     *  @throw std::bad_alloc if there is a problem making the key. Strong
     *                        throw guarantee.
     */
    type::input_map cache_key_(type::input_map inputs) const;

    /// Code factorization for checking if things in a map are ready
    template<typename T>
    std::set<type::key> not_set_guts_(T&& map) const;

    /// Code factorization for asserting that we have a module pointer
    void assert_mod_() const;

    /// The state of the ModuleGraph, which holds the settings
    ModuleGraphPIMPL& graph_() { return m_graph_->pimpl_(); }

    /// The state of the ModuleGraph, which holds the settings
    const ModuleGraphPIMPL& graph_() const { return m_graph_->pimpl_(); }

    /// Is the current module locked or not?
    bool m_locked_ = false;

    /// The object actually implementing the algorithm
    base_ptr m_base_;

    /// The object used to cache calls to this module
    cache_ptr m_cache_;

    /// The settings of this module. Null if there is no implementation.
    std::shared_ptr<ModuleGraph> m_graph_;

    /// The set of property types that his module satisfies
    std::set<type::rtti> m_property_types_;

    /// The names of the Python-only property types this module satisfies
    std::set<std::string> m_python_property_types_;

    /// Timer used to time runs of this module
    utilities::Timer m_timer_;

    /// The table fingerprints are assigned with
    mutable fingerprint_table_ptr m_fingerprints_;

    /// The fingerprint, once it can no longer change
    mutable std::optional<fingerprint_type> m_fingerprint_;

    /// The CallGraph *this was last run with, if it was run through one
    std::shared_ptr<const CallGraph> m_last_run_;

    /// The ModuleManager *this belongs to, if any (see module_manager)
    mm_handle m_mm_;
}; // class ModulePIMPL

} // namespace pluginplay::detail_

#include "module_pimpl.ipp"
