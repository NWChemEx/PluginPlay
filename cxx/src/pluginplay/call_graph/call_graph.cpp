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

#include "../module_manager/detail_/module_manager_pimpl.hpp"
#include <algorithm>
#include <map>
#include <optional>
#include <pluginplay/call_graph/call_graph_class.hpp>
#include <set>
#include <stdexcept>
#include <tuple>
#include <utilities/containers/case_insensitive_map.hpp>
#include <utilities/strings/string_tools.hpp>

namespace pluginplay {
namespace detail_ {
namespace {

using utilities::strings::case_insensitive_equal;
using utilities::strings::tolower_string;

/// Quotes @p str for messages
std::string quote(const std::string& str) { return "\"" + str + "\""; }

/// How a module is described at the start of error messages
std::string describe(const Module& mod) {
    return mod.has_name() ? "Module " + quote(mod.get_name()) :
                            "An unnamed module";
}

/// How a module is described in the middle of messages
std::string named(const Module& mod) {
    return mod.has_name() ? "module " + quote(mod.get_name()) :
                            "an unnamed module";
}

/// The module @p key names in @p mm, or null if there is none
std::shared_ptr<Module> lookup(const ModuleManagerPIMPL* mm,
                               const QualifiedKey& key) noexcept {
    if(mm == nullptr) return nullptr;
    try {
        return mm->at(key);
    } catch(...) { return nullptr; }
}

} // namespace

/** @brief The state of a CallGraph.
 *
 *  The nodes are stored in a vector, the root first. A node's module is an
 *  unlocked copy of the module it was resolved from (its *original*), and holds
 *  the node's settings. The edges are stored by each node, as the index of the
 *  child bound to each submodule, plus, for drivers, the defaults of the
 *  submodules.
 *
 *  What runs is described by a *plan*, which is remade whenever a setting
 *  changes. The plan walks the graph from the root, keeping the drivers that
 *  enclose each place. It makes one module per node and enclosing drivers (a
 *  *place*), holding the node's settings plus the requests of the enclosing
 *  drivers, recorded with the driver source. The usual precedence then decides
 *  which value wins: the user's over the drivers', and the outermost driver's
 *  over the others, since requests are recorded innermost first. Locking locks
 *  the modules of the plan.
 *
 *  A driver's requests are made when the walk reaches it, so the drivers
 *  enclosing it have made theirs, and its conditions see the settings they
 *  leave, as the driver does when it runs.
 */
class CallGraphPIMPL {
public:
    /// How modules are held
    using module_pointer = std::shared_ptr<Module>;

    /// Type of the index of a node
    using index_type = std::size_t;

    /// Type of a key
    using key_type = type::key;

    /// Type of a path of keys from the root
    using path_type = std::vector<key_type>;

    /// Type of a setting: a node and the key of the setting on it
    using setting_type = std::pair<index_type, key_type>;

    /// Type of the edges into each node: the parent, and the submodule key
    using parent_list = std::vector<std::vector<setting_type>>;

    /// Type of the drivers enclosing a place, outermost first
    using context_type = std::vector<std::size_t>;

    /// The kinds of settings an address can name
    enum class kind_type { input, submod };

    /// A node of the call graph
    struct Node {
        /// The settings of the node
        module_pointer module;

        /// The module the node was resolved from
        const Module* original;

        /// The child bound to each submodule
        utilities::CaseInsensitiveMap<index_type> children;

        /// For a driver, the default of each submodule
        utilities::CaseInsensitiveMap<index_type> defaults;
    };

    /// What one of a driver's requests sets
    struct Effect {
        /// The request, for messages
        std::string what;

        /// Must the request take effect?
        bool required;

        /// The module whose input or submodule is set
        const Module* target;

        /// The key the request names the target by, for messages
        std::string module_key;

        /// Is an input set, rather than a submodule?
        bool is_input;

        /// The key of the input or submodule
        key_type key;

        /// For inputs, the input with its new value
        std::shared_ptr<const ModuleInput> input;

        /// For submodules, the node to bind
        index_type child = 0;

        /// Was the target reached below the driver?
        bool applied = false;
    };

    /// The requests of a driver at one place
    struct Frame {
        /// The node of the driver
        index_type driver;

        /// The path of the place, which names the driver as a source
        std::string path;

        /// The name of the driver, for messages
        std::string name;

        /// What the requests set
        std::vector<Effect> effects;

        /// Whether the modules below the driver memoize, if the driver says
        std::optional<bool> memo;

        /// The modules which get the opposite memoization setting
        std::set<const Module*> memo_except;
    };

    /// A node, with the drivers enclosing it
    struct Place {
        /// The node
        index_type node;

        /// The drivers enclosing it
        context_type context;

        /// The module which runs here
        module_pointer module;

        /// The place bound to each submodule
        utilities::CaseInsensitiveMap<std::size_t> children;
    };

    /// The settings a condition must not test: the module, whether an input
    /// is set, and the lowercase key, mapped to the reason, see setters_
    using setter_map =
      std::map<std::tuple<const Module*, bool, std::string>, std::string>;

    /// What runs, see the class documentation
    struct Plan {
        /// The places
        std::vector<Place> places;

        /// The place of the root
        std::size_t root = 0;

        /// The requests of the drivers
        std::vector<Frame> frames;

        /// The settings with no effect
        std::vector<std::string> inactive;

        /// The place of each node and context
        std::map<std::pair<index_type, context_type>, std::size_t> memo;

        /// The number of places of each node
        std::map<index_type, std::size_t> n_places;

        /// The number of places of each node where a driver sets an input
        std::map<std::pair<index_type, std::string>, std::size_t> n_driven;

        /// The edges into each node which run
        parent_list parents;
    };

    /// Resolves @p root, see CallGraph::CallGraph
    explicit CallGraphPIMPL(const Module& root) {
        if(!root.has_module())
            throw std::runtime_error(
              "Module does not contain an implementation");
        std::vector<const Module*> path;
        add_(root, path);
        m_plan = build_plan_();
        assert_ready_(root_module());
    }

    /// Copies the settings of the nodes of @p other, sharing its plan
    CallGraphPIMPL(const CallGraphPIMPL& other) :
      m_index_of(other.m_index_of),
      m_plan(other.m_plan),
      m_locked(other.m_locked) {
        m_nodes.reserve(other.m_nodes.size());
        for(const auto& node : other.m_nodes)
            m_nodes.push_back(Node{std::make_shared<Module>(*node.module),
                                   node.original, node.children,
                                   node.defaults});
    }

    /// Throws if *this is locked
    void assert_unlocked() const {
        if(m_locked)
            throw std::runtime_error(
              "A locked CallGraph can not be changed. Change a copy made with "
              "unlocked_copy instead.");
    }

    /// Remakes the plan after a setting changed. Strong throw guarantee.
    void replan() { m_plan = build_plan_(); }

    /// The module which runs for the root
    Module& root_module() const { return *m_plan.places[m_plan.root].module; }

    /// Locks the modules of the plan, see CallGraph::lock
    void lock() {
        if(m_locked) return;
        assert_ready_(root_module());
        root_module().m_pimpl_->lock();
        m_locked = true;

        const auto* mm = m_nodes.front().module->m_pimpl_->module_manager();
        if(mm != nullptr && mm->m_runtime_)
            for(const auto& msg : m_plan.inactive)
                mm->m_runtime_->logger().warn(msg);
    }

    /// The setting of kind @p kind at @p address. Throws unless there is one
    setting_type setting(const Address& address, kind_type kind) const {
        auto matches = match_settings_(address, kind);
        const std::string what =
          kind == kind_type::input ? "input" : "submodule";
        if(matches.empty())
            throw std::out_of_range("The call graph has no " + what + " " +
                                    quote(address.to_string()));
        if(matches.size() > 1) {
            std::string msg = "The " + what + " " + quote(address.to_string()) +
                              " is ambiguous. It matches";
            for(std::size_t i = 0; i < matches.size(); ++i) {
                const auto& [node, key] = matches[i];
                msg += (i ? ", " : " ") + quote(setting_name(node, key, kind));
            }
            throw std::invalid_argument(msg + ".");
        }
        return matches.front();
    }

    /// The node at @p address. Throws unless there is one
    index_type node(const Address& address) const {
        auto matches = match_nodes_(address);
        if(matches.empty())
            throw std::out_of_range("The call graph has no module at " +
                                    quote(address.to_string()));
        if(matches.size() > 1) {
            std::string msg = "The address " + quote(address.to_string()) +
                              " is ambiguous. It matches the modules";
            for(std::size_t i = 0; i < matches.size(); ++i)
                msg += (i ? ", " : " ") + quote(node_name(matches[i]));
            throw std::invalid_argument(msg + ".");
        }
        return matches.front();
    }

    /// The shortest unique address of setting @p key of node @p index
    std::string setting_name(index_type index, const key_type& key,
                             kind_type kind) const {
        auto paths = paths_to_(index);
        for(auto& path : paths) path.push_back(key);
        return shortest_name_(paths, [&](const Address& address) {
            auto matches = match_settings_(address, kind);
            return matches.size() == 1 && matches.front().first == index;
        });
    }

    /// The shortest unique address of node @p index
    std::string node_name(index_type index) const {
        if(index == 0) return "/";
        return shortest_name_(paths_to_(index), [&](const Address& address) {
            auto matches = match_nodes_(address);
            return matches.size() == 1 && matches.front() == index;
        });
    }

    /// The nodes which run, from the root down, each once
    std::vector<index_type> order() const {
        std::vector<index_type> rv;
        std::set<index_type> seen;
        auto visit = [&](auto&& self, std::size_t place) -> void {
            const auto& p = m_plan.places[place];
            if(seen.insert(p.node).second) rv.push_back(p.node);
            for(const auto& [key, child] : p.children) self(self, child);
        };
        visit(visit, m_plan.root);
        return rv;
    }

    /// Is input @p key of node @p index set by a driver at every place?
    bool linked(index_type index, const key_type& key) const {
        auto places = m_plan.n_places.find(index);
        if(places == m_plan.n_places.end()) return false;
        auto driven = m_plan.n_driven.find({index, tolower_string(key)});
        return driven != m_plan.n_driven.end() &&
               driven->second == places->second;
    }

    /// The keys of the settings of kind @p kind of node @p index
    std::vector<key_type> keys(index_type index, kind_type kind) const {
        std::vector<key_type> rv;
        if(!m_plan.n_places.count(index)) return rv;
        const auto& node = m_nodes[index];
        if(kind == kind_type::submod) {
            for(const auto& [key, request] : node.module->submods())
                rv.push_back(key);
            return rv;
        }
        const auto& pt_inputs = node.module->m_pimpl_->property_type_inputs();
        for(const auto& [key, input] : node.module->inputs())
            if(!pt_inputs.count(key)) rv.push_back(key);
        return rv;
    }

    /** @brief The settings of node @p index, with the drivers' requests.
     *
     *  A copy of the node's module, on which the requests of every driver
     *  enclosing a place of the node are recorded.
     */
    Module view(index_type index) const {
        const auto& node = m_nodes[index];
        Module rv(*node.module);
        auto& pimpl = *rv.m_pimpl_;
        for(const auto& place : m_plan.places) {
            if(place.node != index) continue;
            for(auto f = place.context.rbegin(); f != place.context.rend();
                ++f) {
                const auto& frame  = m_plan.frames[*f];
                const auto source  = Source::driver(frame.path);
                const auto& effect = frame.effects;
                for(const auto& e : effect) {
                    if(e.target != node.original) continue;
                    if(e.is_input) {
                        pimpl.change_input(e.key, *e.input, source);
                        continue;
                    }
                    const auto& child = m_nodes[e.child];
                    auto bound        = std::const_pointer_cast<Module>(
                      child.original->weak_from_this().lock());
                    pimpl.change_submod(e.key, bound ? bound : child.module,
                                        source);
                }
                if(frame.memo) memoization_(pimpl, frame, node.original);
            }
        }
        return rv;
    }

    /// The nodes, the root first
    std::vector<Node> m_nodes;

    /// The node of each module that was resolved
    std::map<const Module*, index_type> m_index_of;

    /// What runs
    Plan m_plan;

    /// Is *this locked?
    bool m_locked = false;

private:
    // -------------------------------------------------------------------------
    // -- Merging
    // -------------------------------------------------------------------------

    /// Makes the node of @p mod, and of the modules below it
    index_type add_(const Module& mod, std::vector<const Module*>& path) {
        if(std::find(path.begin(), path.end(), &mod) != path.end())
            throw std::runtime_error(cycle_(*path.front(), mod));
        auto itr = m_index_of.find(&mod);
        if(itr != m_index_of.end()) return itr->second;

        // Copies share the table, so they share fingerprints and results
        mod.m_pimpl_->fingerprint_table();
        auto copy = std::make_shared<Module>(mod);
        copy->unlock_();
        const auto index = m_nodes.size();
        m_nodes.push_back(Node{std::move(copy), &mod, {}, {}});
        m_index_of.emplace(&mod, index);

        path.push_back(&mod);
        for(const auto& [key, request] : mod.submods()) {
            if(!request.has_module()) continue;
            auto child = add_(request.value(), path);
            m_nodes[index].children.emplace(key, child);
        }
        path.pop_back();
        if(mod.is_driver()) add_named_(mod, index);
        return index;
    }

    /// Merges the modules the driver @p mod may bind, which it names by key
    void add_named_(const Module& mod, index_type index) {
        const auto* mm      = mod.m_pimpl_->module_manager();
        const auto& request = mod.m_pimpl_->developer_request();
        for(const auto& [callback, key] : request.submod_defaults()) {
            auto submod = lookup(mm, key);
            if(!submod) continue;
            std::vector<const Module*> path;
            auto child = add_(*submod, path);
            m_nodes[index].defaults.emplace(callback, child);
        }

        // N.B. Also those of branches not taken, since inputs switch branches
        const auto add_bound = [&](const WiringRequest& wiring) {
            if(wiring.kind() != WiringRequest::kind_type::set_submod) return;
            if(auto submod = lookup(mm, wiring.submod_key())) {
                std::vector<const Module*> path;
                add_(*submod, path);
            }
        };
        for(const auto& wiring : request.requests()) add_bound(wiring);
        for(const auto& chain : request.conditional_wiring())
            for(const auto& branch : chain.branches())
                for(const auto& wiring : branch.requests()) add_bound(wiring);
    }

    // -------------------------------------------------------------------------
    // -- Planning
    // -------------------------------------------------------------------------

    /// Makes the plan, see the class documentation
    Plan build_plan_() const {
        Plan plan;
        std::vector<index_type> stack;
        plan.root = place_(plan, 0, {}, {}, stack);
        report_unapplied_(plan);

        plan.parents.resize(m_nodes.size());
        std::set<std::tuple<index_type, index_type, std::string>> seen;
        for(const auto& place : plan.places)
            for(const auto& [key, child] : place.children) {
                const auto node = plan.places[child].node;
                if(seen.emplace(node, place.node, tolower_string(key)).second)
                    plan.parents[node].emplace_back(place.node, key);
            }
        return plan;
    }

    /// Makes the place of node @p index below the drivers @p context
    std::size_t place_(Plan& plan, index_type index,
                       const context_type& context, const path_type& path,
                       std::vector<index_type>& stack) const {
        const auto id = std::make_pair(index, context);
        if(auto itr = plan.memo.find(id); itr != plan.memo.end())
            return itr->second;
        if(std::find(stack.begin(), stack.end(), index) != stack.end())
            throw std::runtime_error(
              cycle_(*m_nodes.front().original, *m_nodes[index].original));
        stack.push_back(index);

        const auto& node = m_nodes[index];
        auto mod         = std::make_shared<Module>(*node.module);
        auto& pimpl      = *mod->m_pimpl_;

        // Inputs and memoization, innermost driver first so the outermost wins
        std::vector<std::pair<std::size_t, std::size_t>> applied;
        for(auto f = context.rbegin(); f != context.rend(); ++f) {
            auto& frame = plan.frames[*f];
            for(std::size_t i = 0; i < frame.effects.size(); ++i) {
                auto& e = frame.effects[i];
                if(e.target != node.original || !e.is_input) continue;
                e.applied = true;
                pimpl.change_input(e.key, *e.input, Source::driver(frame.path));
                applied.emplace_back(*f, i);
            }
            if(frame.memo) memoization_(pimpl, frame, node.original);
        }
        std::set<std::string> driven;
        for(const auto& [f, i] : applied) {
            const auto& frame = plan.frames[f];
            const auto& e     = frame.effects[i];
            driven.insert(tolower_string(e.key));
            auto source = mod->module_graph().input(e.key).source();
            if(source != Source::driver(frame.path))
                overridden_(plan, frame, e, source.kind());
        }
        ++plan.n_places[index];
        for(const auto& key : driven) ++plan.n_driven[{index, key}];

        // Submodules, see child_
        utilities::CaseInsensitiveMap<index_type> bound;
        for(const auto& [key, request] : node.module->submods()) {
            const auto effects = submod_effects_(plan, index, context, key);
            const bool user    = user_bound_(index, key);
            for(std::size_t j = 0; j < effects.size(); ++j) {
                auto& frame = plan.frames[effects[j].first];
                auto& e     = frame.effects[effects[j].second];
                e.applied   = true;
                if(!user && j == 0) continue;
                overridden_(plan, frame, e,
                            user ? Source::kind_type::user :
                                   Source::kind_type::driver);
            }
            if(auto child = child_(plan, index, context, key))
                bound.emplace(key, *child);
        }

        auto child_context = context;
        if(pimpl.is_driver())
            child_context.push_back(
              frame_(plan, index, context, *mod, bound, path));

        utilities::CaseInsensitiveMap<std::size_t> children;
        for(const auto& [key, child] : bound) {
            auto child_path = path;
            child_path.push_back(key);
            auto place = place_(plan, child, child_context, child_path, stack);
            try {
                pimpl.bind_materialized(key, plan.places[place].module);
            } catch(const std::exception& e) {
                throw std::runtime_error(describe(*node.module) +
                                         ": binding submodule " + quote(key) +
                                         " failed: " + e.what());
            }
            children.emplace(key, place);
        }
        stack.pop_back();

        plan.places.push_back(
          Place{index, context, std::move(mod), std::move(children)});
        plan.memo.emplace(id, plan.places.size() - 1);
        return plan.places.size() - 1;
    }

    /// Records the requests of the driver @p mod, at node @p index below the
    /// drivers @p context
    std::size_t frame_(Plan& plan, index_type index,
                       const context_type& context, const Module& mod,
                       const utilities::CaseInsensitiveMap<index_type>& bound,
                       const path_type& path) const {
        Frame frame{index,
                    Address(path, true).to_string(),
                    mod.has_name() ? quote(mod.get_name()) :
                                     std::string("Unnamed driver"),
                    {},
                    std::nullopt,
                    {}};
        const auto& request = mod.m_pimpl_->developer_request();
        const auto* mm      = mod.m_pimpl_->module_manager();
        check_property_type_inputs_(frame, mod);

        // Every condition is followed, so the errors do not depend on which
        // branches are taken
        const auto& chains = request.conditional_wiring();
        const auto setters = chains.empty() ? setter_map{} : setters_(index);
        std::vector<std::vector<std::pair<const ModuleInput*, std::string>>>
          tested(chains.size());
        for(std::size_t i = 0; i < chains.size(); ++i)
            for(const auto& branch : chains[i].branches()) {
                std::string why;
                const ModuleInput* input = nullptr;
                if(branch.has_condition())
                    input = follow_(plan, frame, index, context, branch,
                                    setters, why);
                tested[i].emplace_back(input, std::move(why));
            }

        // The first branch of each chain whose condition holds
        std::vector<std::pair<const ConditionalWiring::Branch*, std::size_t>>
          taken;
        for(std::size_t i = 0; i < chains.size(); ++i) {
            const auto& branches = chains[i].branches();
            for(std::size_t j = 0; j < branches.size(); ++j) {
                const auto& branch       = branches[j];
                const auto& [input, why] = tested[i][j];
                if(branch.has_condition() && input == nullptr) {
                    add_inactive_(plan, frame.name + ": the condition " +
                                          branch.condition_string() +
                                          " does not hold because " + why);
                    continue;
                }
                if(branch.has_condition() &&
                   !(input->has_value() &&
                     input->value<type::any>() == branch.value()))
                    continue;
                taken.emplace_back(&branch, request.requests().size() + i);
                break;
            }
        }

        // The requests, with the set_target or chain which made them
        std::vector<std::pair<const WiringRequest*, std::size_t>> items;
        for(std::size_t i = 0; i < request.requests().size(); ++i)
            items.emplace_back(&request.requests()[i], i);
        for(const auto& [branch, owner] : taken)
            for(const auto& wiring : branch->requests())
                items.emplace_back(&wiring, owner);

        std::map<std::tuple<const Module*, bool, std::string>,
                 std::pair<std::size_t, std::string>>
          owners;
        for(const auto& [wiring, owner] : items) {
            const auto what = wiring->to_string();
            std::string why;
            auto target = find_(frame, mm, wiring->module_key(), what, why);
            if(!target) {
                inactive_(plan, frame, what, why, wiring->is_required());
                continue;
            }
            if(target.get() == m_nodes[index].original)
                throw std::invalid_argument(
                  fail_(frame, what,
                        "a driver's own inputs and submodules are set with "
                        "change_input and change_submod"));

            const auto& key = wiring->target_key();
            Effect e{what,
                     wiring->is_required(),
                     target.get(),
                     wiring->module_key().to_string(),
                     wiring->sets_input(),
                     key,
                     nullptr};
            if(e.is_input) {
                if(!target->inputs().count(key))
                    throw std::out_of_range(fail_(
                      frame, what, "the module has no input " + quote(key)));
                type::any value;
                if(wiring->is_forward()) {
                    const auto& source = mod.inputs().at(wiring->source_key());
                    // Nothing to forward, so the driver is not ready
                    if(!source.has_value()) continue;
                    value = source.value<type::any>();
                } else {
                    value = wiring->value();
                }
                auto input = target->inputs().at(key).cref_clone();
                try {
                    input.change(std::move(value));
                } catch(const std::exception& ex) {
                    throw std::invalid_argument(fail_(frame, what, ex.what()));
                }
                e.input = std::make_shared<const ModuleInput>(std::move(input));
            } else {
                if(!target->submods().count(key))
                    throw std::out_of_range(
                      fail_(frame, what,
                            "the module has no submodule " + quote(key)));
                if(wiring->is_forward()) {
                    auto itr = bound.find(wiring->source_key());
                    // Nothing to forward, so the driver is not ready
                    if(itr == bound.end()) continue;
                    e.child = itr->second;
                } else {
                    auto submod =
                      find_(frame, mm, wiring->submod_key(), what, why);
                    if(!submod) {
                        inactive_(plan, frame, what, why,
                                  wiring->is_required());
                        continue;
                    }
                    e.child = m_index_of.at(submod.get());
                }
                SubmoduleRequest check(target->submods().at(key));
                try {
                    check.change(m_nodes[e.child].module);
                } catch(const std::exception& ex) {
                    throw std::runtime_error(fail_(frame, what, ex.what()));
                }
            }

            auto id =
              std::make_tuple(e.target, e.is_input, tolower_string(key));
            auto [itr, is_new] = owners.emplace(id, std::pair{owner, what});
            if(!is_new && itr->second.first != owner)
                throw std::invalid_argument(
                  fail_(frame, what,
                        "the same target is set by " + itr->second.second +
                          ". Each target may be set by only one set_target or "
                          "chain."));
            frame.effects.push_back(std::move(e));
        }

        if(const auto& policy = request.memoization_policy()) {
            frame.memo = policy->on;
            for(const auto& key : policy->except) {
                const auto what = std::string("turning memoization ") +
                                  (policy->on ? "off" : "on") + " for " +
                                  quote(key.to_string());
                std::string why;
                auto target = find_(frame, mm, key, what, why);
                if(!target) {
                    inactive_(plan, frame, what, why, false);
                    continue;
                }
                frame.memo_except.insert(target.get());
            }
        }

        report_branch_only_(plan, frame, mod, taken);
        plan.frames.push_back(std::move(frame));
        return plan.frames.size() - 1;
    }

    /// Reports the requests whose targets were not reached below the driver
    void report_unapplied_(Plan& plan) const {
        for(const auto& frame : plan.frames)
            for(const auto& e : frame.effects) {
                if(e.applied) continue;
                std::string why =
                  quote(e.module_key) + " is not in the call graph";
                if(reaches_(frame.driver, e.target))
                    why = (e.target->has_name() ? quote(e.target->get_name()) :
                                                  std::string("The module")) +
                          " was removed from the call graph by another setting";
                inactive_(plan, frame, e.what, why, e.required);
            }
    }

    /// Reports the driver's settings forwarded only by branches not taken
    void report_branch_only_(
      Plan& plan, const Frame& frame, const Module& mod,
      const std::vector<std::pair<const ConditionalWiring::Branch*,
                                  std::size_t>>& taken) const {
        using key_set =
          std::set<std::string, utilities::detail_::CaseInsensitiveLess_>;
        key_set always_inputs, always_submods, taken_inputs, taken_submods,
          branch_inputs, branch_submods;
        const auto add = [](const WiringRequest& wiring, key_set& inputs,
                            key_set& submods) {
            if(!wiring.is_forward()) return;
            auto& keys = wiring.sets_input() ? inputs : submods;
            keys.insert(wiring.source_key());
        };
        const auto& request = mod.m_pimpl_->developer_request();
        for(const auto& wiring : request.requests())
            add(wiring, always_inputs, always_submods);
        for(const auto& chain : request.conditional_wiring())
            for(const auto& branch : chain.branches())
                for(const auto& wiring : branch.requests())
                    add(wiring, branch_inputs, branch_submods);
        for(const auto& [branch, owner] : taken)
            for(const auto& wiring : branch->requests())
                add(wiring, taken_inputs, taken_submods);

        const auto not_taken = [&](const std::string& key) {
            add_inactive_(plan, frame.name + ": " + quote(key) +
                                  " has no effect because no branch that "
                                  "forwards it was taken");
        };
        const auto& defaults = mod.m_pimpl_->default_inputs();
        for(const auto& key : branch_inputs) {
            if(always_inputs.count(key) || taken_inputs.count(key)) continue;
            // Only report what the user changed
            if(mod.inputs().at(key) == defaults.at(key)) continue;
            not_taken(key);
        }
        const auto* mm = mod.m_pimpl_->module_manager();
        for(const auto& key : branch_submods) {
            if(always_submods.count(key) || taken_submods.count(key)) continue;
            const auto& submod = mod.submods().at(key);
            if(!submod.has_module()) continue;
            // Binding the default is not a change
            auto itr = request.submod_defaults().find(key);
            if(itr != request.submod_defaults().end()) {
                auto default_mod = lookup(mm, itr->second);
                if(default_mod && default_mod.get() == &submod.value())
                    continue;
            }
            not_taken(key);
        }
    }

    // -------------------------------------------------------------------------
    // -- Helpers for planning
    // -------------------------------------------------------------------------

    /// Throws if the driver forwards an input of a property type
    static void check_property_type_inputs_(const Frame& frame,
                                            const Module& mod) {
        // N.B. DriverBase checks this as the requests are made, but a driver
        // may satisfy the property type after making the requests
        const auto& pt_inputs = mod.m_pimpl_->property_type_inputs();
        const auto check      = [&](const type::key& key, const auto& what) {
            if(!pt_inputs.count(key)) return;
            throw std::invalid_argument(fail_(
              frame, what,
              quote(key) + " is an input of a property type, so it is passed "
                                "on each call, after the requests are resolved"));
        };
        const auto check_request = [&](const WiringRequest& wiring) {
            if(wiring.kind() != WiringRequest::kind_type::forward_input) return;
            check(wiring.source_key(), wiring.to_string());
        };
        const auto& request = mod.m_pimpl_->developer_request();
        for(const auto& wiring : request.requests()) check_request(wiring);
        for(const auto& chain : request.conditional_wiring())
            for(const auto& branch : chain.branches())
                for(const auto& wiring : branch.requests())
                    check_request(wiring);
    }

    /** @brief The input the condition of @p branch tests.
     *
     *  The address is followed from the driver at node @p index, through the
     *  submodules as the drivers @p context bind them, see child_, and the
     *  input has the value those drivers leave, see input_.
     *
     *  @return The input, or null if the address can not be followed, in
     *          which case @p why says why.
     *
     *  @throw std::invalid_argument if the input is an input of a property
     *                               type, or if the driver, or a driver below
     *                               it, sets the input or a submodule on the
     *                               way (see setters_).
     */
    const ModuleInput* follow_(const Plan& plan, const Frame& frame,
                               index_type index, const context_type& context,
                               const ConditionalWiring::Branch& branch,
                               const setter_map& setters,
                               std::string& why) const {
        const auto what  = "testing whether " + branch.condition_string();
        const auto check = [&](index_type node, bool is_input,
                               const key_type& key) {
            auto itr = setters.find(
              {m_nodes[node].original, is_input, tolower_string(key)});
            if(itr != setters.end())
                throw std::invalid_argument(fail_(frame, what, itr->second));
        };

        const auto& keys = branch.setting().keys();
        auto current     = index;
        for(std::size_t i = 0; i + 1 < keys.size(); ++i) {
            const auto& mod = *m_nodes[current].module;
            if(!mod.submods().count(keys[i])) {
                why = named(mod) + " has no submodule " + quote(keys[i]);
                return nullptr;
            }
            check(current, false, keys[i]);
            auto child = child_(plan, current, context, keys[i]);
            if(!child) {
                why = "submodule " + quote(keys[i]) + " of " + named(mod) +
                      " is not set";
                return nullptr;
            }
            current = *child;
        }

        const auto& mod = *m_nodes[current].module;
        const auto& key = keys.back();
        if(!mod.inputs().count(key)) {
            why = named(mod) + " has no input " + quote(key);
            return nullptr;
        }
        if(mod.m_pimpl_->property_type_inputs().count(key))
            throw std::invalid_argument(fail_(
              frame, what,
              quote(key) + " is an input of a property type, so it is passed "
                           "on each call, after the requests are resolved"));
        check(current, true, key);
        return &input_(plan, current, context, key);
    }

    /** @brief The settings which the driver at node @p index, or a driver
     *         below it, sets in any branch.
     *
     *  A condition must not test these, since it would not see the value the
     *  module runs with. The drivers below are found through the bindings of
     *  the nodes, the defaults of the drivers' submodules, and the modules the
     *  drivers bind in any branch, so the result does not depend on the
     *  settings.
     */
    setter_map setters_(index_type index) const {
        setter_map rv;
        std::vector<index_type> order{index};
        std::set<index_type> seen{index};
        // The keys leading from the driver to a node, if it is reached that way
        std::map<index_type, path_type> path_to{{index, {}}};
        const auto visit = [&](index_type from, index_type to,
                               const key_type* key) {
            if(!seen.insert(to).second) return;
            order.push_back(to);
            auto itr = path_to.find(from);
            if(key == nullptr || itr == path_to.end()) return;
            auto keys = itr->second;
            keys.push_back(*key);
            path_to.emplace(to, std::move(keys));
        };

        using kind = WiringRequest::kind_type;
        for(std::size_t n = 0; n < order.size(); ++n) {
            const auto current = order[n];
            const auto& node   = m_nodes[current];
            for(const auto& [key, child] : node.children)
                visit(current, child, &key);
            for(const auto& [key, child] : node.defaults)
                visit(current, child, &key);
            if(!node.module->is_driver()) continue;

            const auto& mod   = *node.module;
            const auto* mm    = mod.m_pimpl_->module_manager();
            const auto who    = current == index ? std::string("the driver") :
                                mod.has_name()   ? quote(mod.get_name()) :
                                                   std::string("a driver");
            const auto record = [&](const WiringRequest& wiring) {
                if(wiring.kind() == kind::set_submod)
                    if(auto submod = lookup(mm, wiring.submod_key()))
                        if(auto itr = m_index_of.find(submod.get());
                           itr != m_index_of.end())
                            visit(current, itr->second, nullptr);
                auto target = lookup(mm, wiring.module_key());
                if(!target) return;
                const auto& key = wiring.target_key();
                auto why =
                  who +
                  (wiring.sets_input() ? " sets input " : " binds submodule ") +
                  quote(key) + " of " + named(*target);
                if(wiring.kind() == kind::forward_input)
                    why += " to its input " + quote(wiring.source_key());
                else if(wiring.kind() == kind::forward_submod)
                    why += " to its submodule " + quote(wiring.source_key());
                why += " after the condition is tested";
                auto itr = path_to.find(current);
                if(wiring.kind() == kind::forward_input &&
                   itr != path_to.end()) {
                    auto keys = itr->second;
                    keys.push_back(wiring.source_key());
                    why += ", so test " + quote(Address(keys).to_string()) +
                           " instead";
                }
                rv.emplace(std::make_tuple(target.get(), wiring.sets_input(),
                                           tolower_string(key)),
                           std::move(why));
            };
            const auto& request = mod.m_pimpl_->developer_request();
            for(const auto& wiring : request.requests()) record(wiring);
            for(const auto& chain : request.conditional_wiring())
                for(const auto& branch : chain.branches())
                    for(const auto& wiring : branch.requests()) record(wiring);
        }
        return rv;
    }

    /// The requests of the drivers @p context for submodule @p key of node
    /// @p index, outermost driver first, as (frame, effect) indices
    std::vector<std::pair<std::size_t, std::size_t>> submod_effects_(
      const Plan& plan, index_type index, const context_type& context,
      const key_type& key) const {
        std::vector<std::pair<std::size_t, std::size_t>> rv;
        const auto* original = m_nodes[index].original;
        for(auto f : context) {
            const auto& effects = plan.frames[f].effects;
            for(std::size_t i = 0; i < effects.size(); ++i) {
                const auto& e = effects[i];
                if(e.target != original || e.is_input) continue;
                if(case_insensitive_equal(e.key, key)) rv.emplace_back(f, i);
            }
        }
        return rv;
    }

    /// Did the user bind submodule @p key of node @p index?
    bool user_bound_(index_type index, const key_type& key) const {
        const auto own = m_nodes[index].module->module_graph().submod(key);
        return own.has_value() &&
               own.source().kind() >= Source::kind_type::user;
    }

    /** @brief The node bound to submodule @p key of node @p index below the
     *         drivers @p context.
     *
     *  The user's binding, else the outermost driver's, else the plugin's or
     *  developer's, else, for a driver, the default of the submodule.
     *
     *  @return The node, or nothing if the submodule is not bound.
     */
    std::optional<index_type> child_(const Plan& plan, index_type index,
                                     const context_type& context,
                                     const key_type& key) const {
        const auto& node = m_nodes[index];
        if(!user_bound_(index, key)) {
            auto effects = submod_effects_(plan, index, context, key);
            if(!effects.empty())
                return plan.frames[effects.front().first]
                  .effects[effects.front().second]
                  .child;
        }
        if(auto itr = node.children.find(key); itr != node.children.end())
            return itr->second;
        if(auto itr = node.defaults.find(key); itr != node.defaults.end())
            return itr->second;
        return std::nullopt;
    }

    /** @brief Input @p key of node @p index, as the drivers @p context leave
     *         it.
     *
     *  The user's value, else the outermost driver's, else the plugin's or
     *  developer's. This is the precedence of the records place_ makes.
     */
    const ModuleInput& input_(const Plan& plan, index_type index,
                              const context_type& context,
                              const key_type& key) const {
        const auto& node = m_nodes[index];
        const auto& own  = node.module->inputs().at(key);
        const auto mine  = node.module->module_graph().input(key);
        if(mine.has_value() && mine.source().kind() >= Source::kind_type::user)
            return own;
        for(auto f : context)
            for(const auto& e : plan.frames[f].effects)
                if(e.target == node.original && e.is_input &&
                   case_insensitive_equal(e.key, key))
                    return *e.input;
        return own;
    }

    /** @brief Finds the module named @p key for a request of a driver.
     *
     *  @return The module, or null if its plugin is not loaded, in which case
     *          @p why says so.
     *
     *  @throw std::runtime_error if the driver is not in a ModuleManager.
     *  @throw std::out_of_range if no module has the key.
     *  @throw std::invalid_argument if the key is ambiguous.
     */
    static module_pointer find_(const Frame& frame,
                                const ModuleManagerPIMPL* mm,
                                const QualifiedKey& key,
                                const std::string& what, std::string& why) {
        if(mm == nullptr)
            throw std::runtime_error(
              fail_(frame, what,
                    "the driver is not in a ModuleManager, so " +
                      quote(key.to_string()) + " can not be found"));
        try {
            return mm->at(key);
        } catch(const std::out_of_range& e) {
            if(key.is_qualified() && !key.plugin().empty() &&
               !mm->has_plugin(key.plugin())) {
                why = "plugin " + quote(key.plugin()) + " is not loaded";
                return nullptr;
            }
            throw std::out_of_range(fail_(frame, what, e.what()));
        } catch(const std::invalid_argument& e) {
            throw std::invalid_argument(fail_(frame, what, e.what()));
        }
    }

    /// Records the memoization setting of @p frame for the module @p original
    static void memoization_(ModulePIMPL& pimpl, const Frame& frame,
                             const Module* original) {
        const bool on =
          frame.memo_except.count(original) ? !*frame.memo : *frame.memo;
        if(on)
            pimpl.turn_on_memoization(Source::driver(frame.path));
        else
            pimpl.turn_off_memoization(Source::driver(frame.path));
    }

    /// Is @p target below node @p index, ignoring the drivers' requests?
    bool reaches_(index_type index, const Module* target) const {
        std::set<index_type> seen;
        std::vector<index_type> stack{index};
        while(!stack.empty()) {
            auto current = stack.back();
            stack.pop_back();
            if(!seen.insert(current).second) continue;
            const auto& node = m_nodes[current];
            if(current != index && node.original == target) return true;
            for(const auto& [key, child] : node.children)
                stack.push_back(child);
            for(const auto& [key, child] : node.defaults)
                if(!node.children.count(key)) stack.push_back(child);
        }
        return false;
    }

    /// Reports a request another setting overrode
    static void overridden_(Plan& plan, const Frame& frame, const Effect& e,
                            Source::kind_type winner) {
        std::string why = "an enclosing driver sets the same target";
        if(winner == Source::kind_type::user)
            why = "the user sets the same target";
        else if(winner == Source::kind_type::call_graph)
            why = "the call graph sets the same target";
        inactive_(plan, frame, e.what, why, e.required);
    }

    /// Records, or throws for, a setting which has no effect
    static void inactive_(Plan& plan, const Frame& frame,
                          const std::string& what, const std::string& why,
                          bool required) {
        auto msg = frame.name + ": " + what + " has no effect because " + why;
        if(required) throw std::runtime_error(msg + ", but it is required");
        add_inactive_(plan, std::move(msg));
    }

    /// Records @p msg, unless it is recorded already
    static void add_inactive_(Plan& plan, std::string msg) {
        auto& list = plan.inactive;
        if(std::find(list.begin(), list.end(), msg) == list.end())
            list.push_back(std::move(msg));
    }

    /// The message for a failed request
    static std::string fail_(const Frame& frame, const std::string& what,
                             const std::string& reason) {
        return frame.name + ": " + what + " failed: " + reason;
    }

    /// The message for a cycle through @p mod below @p root
    static std::string cycle_(const Module& root, const Module& mod) {
        return describe(root) +
               " can not be resolved: its call graph has a cycle through " +
               named(mod) + ".";
    }

    /// Throws unless @p mod is ready, except for its property types' inputs
    static void assert_ready_(const Module& mod) {
        // The inputs of the property types are given when the module runs
        type::input_map pt_inputs;
        for(const auto& key : mod.m_pimpl_->property_type_inputs())
            pt_inputs.emplace(key, ModuleInput{});
        if(mod.ready(pt_inputs)) return;
        throw std::runtime_error(describe(mod) + " is not ready to run:\n" +
                                 print_not_ready(mod, pt_inputs));
    }

    // -------------------------------------------------------------------------
    // -- Addressing
    // -------------------------------------------------------------------------

    /// Does a path from the root to @p index end with the first @p n keys?
    static bool ends_with_(const parent_list& parents, index_type index,
                           const path_type& keys, std::size_t n,
                           bool anchored) {
        if(n == 0) return !anchored || index == 0;
        for(const auto& [parent, key] : parents[index])
            if(case_insensitive_equal(key, keys[n - 1]) &&
               ends_with_(parents, parent, keys, n - 1, anchored))
                return true;
        return false;
    }

    /** @brief The settings of kind @p kind @p address matches.
     *
     *  Inputs which no driver sets everywhere (free inputs) are matched
     *  first. Only if none match are the other (linked) inputs matched.
     */
    std::vector<setting_type> match_settings_(const Address& address,
                                              kind_type kind) const {
        std::vector<setting_type> rv;
        if(address.empty()) return rv;
        const auto& path    = address.keys();
        const auto prefix_n = path.size() - 1;
        for(index_type index = 0; index < m_nodes.size(); ++index)
            for(const auto& key : keys(index, kind))
                if(case_insensitive_equal(key, path.back()) &&
                   ends_with_(m_plan.parents, index, path, prefix_n,
                              address.anchored()))
                    rv.emplace_back(index, key);
        if(kind != kind_type::input) return rv;

        std::vector<setting_type> free;
        for(const auto& [index, key] : rv)
            if(!linked(index, key)) free.emplace_back(index, key);
        return free.empty() ? rv : free;
    }

    /// The nodes @p address matches. The address with no keys is the root
    std::vector<index_type> match_nodes_(const Address& address) const {
        if(address.empty()) return {0};
        std::vector<index_type> rv;
        const auto& path = address.keys();
        for(index_type index = 0; index < m_nodes.size(); ++index)
            if(m_plan.n_places.count(index) &&
               ends_with_(m_plan.parents, index, path, path.size(),
                          address.anchored()))
                rv.push_back(index);
        return rv;
    }

    /// The paths from the root to node @p index
    std::vector<path_type> paths_to_(index_type index) const {
        if(index == 0) return {path_type{}};
        std::vector<path_type> rv;
        for(const auto& [parent, key] : m_plan.parents[index])
            for(auto path : paths_to_(parent)) {
                path.push_back(key);
                rv.push_back(std::move(path));
            }
        return rv;
    }

    /// The shortest suffix of @p paths for which @p is_unique is true
    template<typename FunctionType>
    static std::string shortest_name_(const std::vector<path_type>& paths,
                                      FunctionType&& is_unique) {
        std::size_t longest = 0;
        for(const auto& path : paths) longest = std::max(longest, path.size());
        for(std::size_t n = 1; n <= longest; ++n)
            for(const auto& path : paths) {
                if(path.size() < n) continue;
                Address address(path_type(path.end() - n, path.end()));
                if(is_unique(address)) return address.to_string();
            }
        // Every suffix also ends a longer path, so the address must be anchored
        return Address(paths.front(), true).to_string();
    }
};

} // namespace detail_

using kind_type = detail_::CallGraphPIMPL::kind_type;

CallGraph::CallGraph(const Module& root) :
  m_pimpl_(std::make_unique<pimpl_type>(root)) {}

CallGraph::CallGraph(const CallGraph& other) :
  m_pimpl_(std::make_unique<pimpl_type>(*other.m_pimpl_)) {}

CallGraph::CallGraph(CallGraph&& other) noexcept = default;

CallGraph& CallGraph::operator=(const CallGraph& rhs) {
    if(this != &rhs) CallGraph(rhs).m_pimpl_.swap(m_pimpl_);
    return *this;
}

CallGraph& CallGraph::operator=(CallGraph&& rhs) noexcept = default;

CallGraph::~CallGraph() noexcept = default;

CallGraph::name_list CallGraph::settings() const {
    name_list rv;
    for(auto index : m_pimpl_->order())
        for(const auto& key : m_pimpl_->keys(index, kind_type::input))
            if(!m_pimpl_->linked(index, key))
                rv.push_back(
                  m_pimpl_->setting_name(index, key, kind_type::input));
    return rv;
}

CallGraph::input_setting CallGraph::input(const address_type& address) const {
    auto [index, key] = m_pimpl_->setting(address, kind_type::input);
    return m_pimpl_->view(index).module_graph().input(key);
}

CallGraph::submod_setting CallGraph::submod(const address_type& address) const {
    auto [index, key] = m_pimpl_->setting(address, kind_type::submod);
    return m_pimpl_->view(index).module_graph().submod(key);
}

CallGraph::memoization_setting CallGraph::memoization(
  const address_type& address) const {
    auto index = m_pimpl_->node(address);
    return m_pimpl_->view(index).module_graph().memoization();
}

CallGraph::name_list CallGraph::inactive_settings() const {
    return m_pimpl_->m_plan.inactive;
}

void CallGraph::turn_off_memoization(const address_type& address) {
    m_pimpl_->assert_unlocked();
    auto& mod = *m_pimpl_->m_nodes[m_pimpl_->node(address)].module;
    Module saved(mod);
    mod.m_pimpl_->turn_off_memoization(Source::call_graph());
    replan_(mod, saved);
}

void CallGraph::turn_on_memoization(const address_type& address) {
    m_pimpl_->assert_unlocked();
    auto& mod = *m_pimpl_->m_nodes[m_pimpl_->node(address)].module;
    Module saved(mod);
    mod.m_pimpl_->turn_on_memoization(Source::call_graph());
    replan_(mod, saved);
}

void CallGraph::split(const address_type& address) {
    m_pimpl_->assert_unlocked();
    auto [parent, key] = m_pimpl_->setting(address, kind_type::submod);
    auto& nodes        = m_pimpl_->m_nodes;
    auto itr           = nodes[parent].children.find(key);
    if(itr == nodes[parent].children.end())
        throw std::invalid_argument(
          "Only submodules bound before resolving can be split, and \"" +
          address.to_string() + "\" was bound by a driver.");
    const auto child = itr->second;

    std::size_t n_parents = 0;
    for(const auto& node : nodes)
        for(const auto& [k, c] : node.children) n_parents += (c == child);
    if(n_parents < 2) return;

    auto saved           = nodes;
    const auto& original = nodes[child];
    detail_::CallGraphPIMPL::Node copy{
      std::make_shared<Module>(*original.module), original.original,
      original.children, original.defaults};
    nodes.push_back(std::move(copy));
    nodes[parent].children.at(key) = nodes.size() - 1;
    try {
        m_pimpl_->replan();
    } catch(...) {
        nodes = std::move(saved);
        throw;
    }
}

CallGraph::name_list CallGraph::nodes() const {
    name_list rv;
    for(auto index : m_pimpl_->order())
        rv.push_back(m_pimpl_->node_name(index));
    return rv;
}

void CallGraph::lock() { m_pimpl_->lock(); }

bool CallGraph::locked() const noexcept { return m_pimpl_->m_locked; }

CallGraph CallGraph::unlocked_copy() const {
    CallGraph rv(*this);
    rv.m_pimpl_->m_locked = false;
    return rv;
}

Module& CallGraph::root_module() {
    lock();
    return m_pimpl_->root_module();
}

type::result_map CallGraph::run(type::input_map inputs) {
    return root_module().run(std::move(inputs));
}

std::string CallGraph::profile_info() const {
    if(!locked()) return "";
    return m_pimpl_->root_module().profile_info();
}

std::pair<Module*, type::key> CallGraph::find_input_(
  const address_type& address) {
    m_pimpl_->assert_unlocked();
    auto [index, key] = m_pimpl_->setting(address, kind_type::input);
    return {m_pimpl_->m_nodes[index].module.get(), key};
}

void CallGraph::replan_(Module& changed, const Module& saved) {
    try {
        m_pimpl_->replan();
    } catch(...) {
        changed = saved;
        throw;
    }
}

} // namespace pluginplay
