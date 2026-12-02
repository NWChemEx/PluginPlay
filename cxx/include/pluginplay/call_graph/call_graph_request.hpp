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
#include <cstddef>
#include <deque>
#include <optional>
#include <pluginplay/call_graph/conditional_wiring.hpp>
#include <pluginplay/call_graph/wiring_request.hpp>
#include <utilities/containers/case_insensitive_map.hpp>
#include <vector>

namespace pluginplay {

class ModuleBase;
class DriverBase;
class DriverInput;
class DriverSubmodule;

namespace detail_ {
class ModulePIMPL;
} // namespace detail_

/** @brief What a driver sets on the modules below it.
 *
 *  A CallGraphRequest is an ordered list of wiring requests (see
 *  WiringRequest), plus the conditional chains (see ConditionalWiring), the
 *  default modules of the driver's submodules, and the memoization policy of
 *  a driver. It is data: it names its targets by key and resolves nothing
 *  itself.
 *
 *  The request of a driver is filled in the driver's constructor through
 *  DriverBase, DriverInput, and DriverSubmodule. It is resolved when a
 *  CallGraph holding the driver is resolved (see CallGraph).
 */
class CallGraphRequest {
public:
    /// Type used for input and submodule keys
    using key_type = WiringRequest::key_type;

    /// Type used for module keys
    using qualified_key = WiringRequest::qualified_key;

    /// Type of the container holding the requests
    using request_list_type = std::deque<WiringRequest>;

    /// Type of the container holding the conditional chains
    using chain_list_type = std::deque<ConditionalWiring>;

    /// Type of the map from the driver's submodules to their default modules
    using submod_default_map = utilities::CaseInsensitiveMap<qualified_key>;

    /// Whether the modules below a driver memoize
    struct MemoizationPolicy {
        /// Should the modules memoize?
        bool on = true;

        /// The modules which get the opposite setting
        std::vector<qualified_key> except;

        /// Two policies are equal if their members are
        bool operator==(const MemoizationPolicy& rhs) const noexcept {
            return on == rhs.on && except == rhs.except;
        }
    };

    /// Type of the (optional) memoization policy
    using memoization_policy_type = std::optional<MemoizationPolicy>;

    /// Makes an empty request, e.g., the request of a module which is not a
    /// driver
    CallGraphRequest() = default;

    /// Deep copies @p rhs
    CallGraphRequest(const CallGraphRequest& rhs);

    /// Takes the state of @p rhs
    CallGraphRequest(CallGraphRequest&& rhs) noexcept;

    /// Replaces the state of *this with a deep copy of @p rhs
    CallGraphRequest& operator=(const CallGraphRequest& rhs);

    /// Replaces the state of *this with the state of @p rhs
    CallGraphRequest& operator=(CallGraphRequest&& rhs) noexcept;

    /// Default no-throw dtor
    ~CallGraphRequest() noexcept = default;

    /// The requests outside of chains, in the order they were made
    const request_list_type& requests() const noexcept { return m_requests_; }

    /// The conditional chains, in the order they were started
    const chain_list_type& conditional_wiring() const noexcept {
        return m_chains_;
    }

    /// The default modules of the driver's submodules
    const submod_default_map& submod_defaults() const noexcept {
        return m_submod_defaults_;
    }

    /// The memoization policy, if one was requested
    const memoization_policy_type& memoization_policy() const noexcept {
        return m_memoization_;
    }

    /// True if nothing has been requested and false otherwise
    bool empty() const noexcept {
        return m_requests_.empty() && m_chains_.empty() &&
               m_submod_defaults_.empty() && !m_memoization_.has_value();
    }

    /** @brief Determines if *this and @p rhs request the same things.
     *
     *  @param[in] rhs The request to compare to.
     *
     *  @return True if *this and @p rhs hold the same requests, chains,
     *          defaults, and memoization policy, and false otherwise.
     *
     *  @throw None No throw guarantee.
     */
    bool operator==(const CallGraphRequest& rhs) const noexcept;

    /// Negates operator==
    bool operator!=(const CallGraphRequest& rhs) const noexcept {
        return !(*this == rhs);
    }

private:
    // Only drivers, through the classes below, can forward their inputs and
    // submodules, and start chains
    friend class DriverBase;
    friend class DriverInput;
    friend class DriverSubmodule;
    friend class ConditionalWiring;

    /// Makes the developer's request of @p driver, whose keys are checked
    explicit CallGraphRequest(const ModuleBase& driver) noexcept :
      m_driver_(&driver) {}

    /// Forwards the driver's input @p input_key to a module below the driver
    WiringRequest& forward_input(qualified_key module_key,
                                 key_type target_input_key, key_type input_key);

    /// Forwards the driver's submodule @p callback_key to a module below it
    WiringRequest& forward_submod(qualified_key module_key,
                                  key_type target_callback_key,
                                  key_type callback_key);

    /// Starts a chain whose first branch applies if @p setting == @p value
    ConditionalWiring& when(Address setting, type::any value);

    /// Requests whether the modules below the driver memoize
    void wire_memoization(bool on, std::vector<qualified_key> except = {});

    /// Sets the module bound to the driver's submodule if the user binds none
    void set_submod_default(key_type callback_key, qualified_key submod_key);

    /// Adds a request outside of any chain
    WiringRequest& add_(WiringRequest request);

    /// Throws if the driver has no input @p key
    void assert_driver_input_(const key_type& key) const;

    /// Throws if the driver has no submodule @p key
    void assert_driver_submod_(const key_type& key) const;

    /// Throws if @p setting can not be the address of a condition
    void assert_condition_(const Address& setting) const;

    /// Records that @p owner sets the target of @p request, or throws
    void claim_(const WiringRequest& request, std::size_t owner);

    /// Points the chains at *this, after a copy or move
    void adopt_children_() noexcept;

    /// One target claimed by a set_target or a chain
    struct Claim {
        qualified_key module_key;
        bool is_input;
        key_type target_key;
        std::size_t owner;
    };

    /// The driver whose keys are checked, if any
    const ModuleBase* m_driver_ = nullptr;

    /// The requests outside of chains
    request_list_type m_requests_;

    /// The conditional chains
    chain_list_type m_chains_;

    /// The default modules of the driver's submodules
    submod_default_map m_submod_defaults_;

    /// The memoization policy
    memoization_policy_type m_memoization_;

    /// The targets set by the developer, with what set them
    std::vector<Claim> m_claims_;

    /// The ID the next set_target or chain claims its targets with
    std::size_t m_next_owner_ = 0;
};

} // namespace pluginplay
