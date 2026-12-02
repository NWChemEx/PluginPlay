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

#include "../module/detail_/module_pimpl.hpp"
#include <algorithm>
#include <map>
#include <pluginplay/call_graph/call_graph_class.hpp>
#include <stdexcept>
#include <utilities/containers/case_insensitive_map.hpp>
#include <utilities/strings/string_tools.hpp>

namespace pluginplay {
namespace detail_ {
namespace {

/// How a module is described in error messages
std::string describe(const Module& mod) {
    return mod.has_name() ? "Module \"" + mod.get_name() + "\"" :
                            "An unnamed module";
}

} // namespace

/** @brief The state of a CallGraph.
 *
 *  The nodes are stored in a vector, the root first. A node's module is an
 *  unlocked copy of the module it was resolved from, and holds the node's
 *  settings. The edges are stored by each node, as the index of the child
 *  bound to each submodule. The submodule bindings of a node's module still
 *  name the modules that were resolved; only the edges name nodes.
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

    /// The kinds of settings an address can name
    enum class kind_type { input, submod };

    /// A node of the call graph
    struct Node {
        /// The settings of the node
        module_pointer module;

        /// The child bound to each submodule
        utilities::CaseInsensitiveMap<index_type> children;
    };

    /// Resolves @p root, see CallGraph::CallGraph
    explicit CallGraphPIMPL(const Module& root) {
        if(!root.has_module())
            throw std::runtime_error(
              "Module does not contain an implementation");
        // Cycles are found first, since checking readiness recurses
        std::map<const Module*, index_type> seen;
        std::vector<const Module*> path;
        add_(root, seen, path);
        assert_ready_(root);
    }

    /// Copies the settings of the nodes of @p other, sharing its modules
    CallGraphPIMPL(const CallGraphPIMPL& other) :
      m_materialized(other.m_materialized) {
        m_nodes.reserve(other.m_nodes.size());
        for(const auto& node : other.m_nodes)
            m_nodes.push_back(
              Node{std::make_shared<Module>(*node.module), node.children});
    }

    /// Throws if *this is locked
    void assert_unlocked() const {
        if(!m_materialized.empty())
            throw std::runtime_error(
              "A locked CallGraph can not be changed. Change a copy made with "
              "unlocked_copy instead.");
    }

    /// The setting of kind @p kind at @p address. Throws unless there is one
    setting_type setting(const Address& address, kind_type kind) const {
        auto matches = match_settings_(address, kind);
        const std::string what =
          kind == kind_type::input ? "input" : "submodule";
        if(matches.empty())
            throw std::out_of_range("The call graph has no " + what + " \"" +
                                    address.to_string() + "\"");
        if(matches.size() > 1) {
            std::string msg = "The " + what + " \"" + address.to_string() +
                              "\" is ambiguous. It matches";
            for(std::size_t i = 0; i < matches.size(); ++i) {
                const auto& [node, key] = matches[i];
                msg +=
                  (i ? ", \"" : " \"") + setting_name(node, key, kind) + "\"";
            }
            throw std::invalid_argument(msg + ".");
        }
        return matches.front();
    }

    /// The node at @p address. Throws unless there is one
    index_type node(const Address& address) const {
        auto matches = match_nodes_(address);
        if(matches.empty())
            throw std::out_of_range("The call graph has no module at \"" +
                                    address.to_string() + "\"");
        if(matches.size() > 1) {
            std::string msg = "The address \"" + address.to_string() +
                              "\" is ambiguous. It matches the modules";
            for(std::size_t i = 0; i < matches.size(); ++i)
                msg += (i ? ", \"" : " \"") + node_name(matches[i]) + "\"";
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

    /// The nodes, from the root down, each once
    std::vector<index_type> order() const {
        std::vector<index_type> rv;
        std::vector<bool> seen(m_nodes.size(), false);
        auto visit = [&](auto&& self, index_type index) -> void {
            if(seen[index]) return;
            seen[index] = true;
            rv.push_back(index);
            for(const auto& [key, child] : m_nodes[index].children)
                self(self, child);
        };
        visit(visit, 0);
        return rv;
    }

    /// The keys of the settings of kind @p kind of node @p index
    std::vector<key_type> keys(index_type index, kind_type kind) const {
        std::vector<key_type> rv;
        const auto& node = m_nodes[index];
        if(kind == kind_type::submod) {
            for(const auto& [key, child] : node.children) rv.push_back(key);
            return rv;
        }
        const auto& pt_inputs = node.module->m_pimpl_->property_type_inputs();
        for(const auto& [key, input] : node.module->inputs())
            if(!pt_inputs.count(key)) rv.push_back(key);
        return rv;
    }

    /// Makes the materialized modules of the nodes, see CallGraph::lock
    void lock() {
        if(!m_materialized.empty()) return;
        std::vector<module_pointer> materialized(m_nodes.size());
        auto make = [&](auto&& self, index_type index) -> void {
            if(materialized[index]) return;
            const auto& node = m_nodes[index];
            for(const auto& [key, child] : node.children) self(self, child);
            auto mod = std::make_shared<Module>(*node.module);
            for(const auto& [key, child] : node.children)
                mod->m_pimpl_->bind_materialized(key, materialized[child]);
            mod->m_pimpl_->lock();
            materialized[index] = std::move(mod);
        };
        make(make, 0);

        assert_ready_(*materialized.front());
        m_materialized = std::move(materialized);
    }

    /// The nodes, the root first
    std::vector<Node> m_nodes;

    /// The materialized module of each node. Empty unless *this is locked
    std::vector<module_pointer> m_materialized;

private:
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

    /// Makes the node of @p mod, and of the modules below it
    index_type add_(const Module& mod,
                    std::map<const Module*, index_type>& seen,
                    std::vector<const Module*>& path) {
        if(std::find(path.begin(), path.end(), &mod) != path.end())
            throw std::runtime_error(describe(*path.front()) +
                                     " can not be resolved: its call graph "
                                     "has a cycle through " +
                                     (mod.has_name() ?
                                        "module \"" + mod.get_name() + "\"" :
                                        "an unnamed module") +
                                     ".");
        auto itr = seen.find(&mod);
        if(itr != seen.end()) return itr->second;
        // TODO: Resolve drivers, and remove the old path in Module::run
        if(mod.is_driver())
            throw std::runtime_error(
              "Resolving a call graph with a driver is not supported yet.");

        // Copies share the table, so they share fingerprints and results
        mod.m_pimpl_->fingerprint_table();
        auto copy = std::make_shared<Module>(mod);
        copy->unlock_();
        const auto index = m_nodes.size();
        m_nodes.push_back(Node{std::move(copy), {}});
        seen.emplace(&mod, index);

        path.push_back(&mod);
        for(const auto& [key, request] : mod.submods()) {
            if(!request.has_module()) continue;
            auto child = add_(request.value(), seen, path);
            m_nodes[index].children.emplace(key, child);
        }
        path.pop_back();
        return index;
    }

    /// The edges into each node
    parent_list parents_() const {
        parent_list rv(m_nodes.size());
        for(index_type index = 0; index < m_nodes.size(); ++index)
            for(const auto& [key, child] : m_nodes[index].children)
                rv[child].emplace_back(index, key);
        return rv;
    }

    /// Does a path from the root to @p index end with the first @p n keys?
    static bool ends_with_(const parent_list& parents, index_type index,
                           const path_type& keys, std::size_t n,
                           bool anchored) {
        using utilities::strings::case_insensitive_equal;
        if(n == 0) return !anchored || index == 0;
        for(const auto& [parent, key] : parents[index])
            if(case_insensitive_equal(key, keys[n - 1]) &&
               ends_with_(parents, parent, keys, n - 1, anchored))
                return true;
        return false;
    }

    /// The settings of kind @p kind @p address matches
    std::vector<setting_type> match_settings_(const Address& address,
                                              kind_type kind) const {
        using utilities::strings::case_insensitive_equal;
        std::vector<setting_type> rv;
        if(address.empty()) return rv;
        const auto& path    = address.keys();
        const auto parents  = parents_();
        const auto prefix_n = path.size() - 1;
        for(index_type index = 0; index < m_nodes.size(); ++index)
            for(const auto& key : keys(index, kind))
                if(case_insensitive_equal(key, path.back()) &&
                   ends_with_(parents, index, path, prefix_n,
                              address.anchored()))
                    rv.emplace_back(index, key);
        return rv;
    }

    /// The nodes @p address matches. The address with no keys is the root
    std::vector<index_type> match_nodes_(const Address& address) const {
        if(address.empty()) return {0};
        std::vector<index_type> rv;
        const auto parents = parents_();
        const auto& path   = address.keys();
        for(index_type index = 0; index < m_nodes.size(); ++index)
            if(ends_with_(parents, index, path, path.size(),
                          address.anchored()))
                rv.push_back(index);
        return rv;
    }

    /// The paths from the root to node @p index
    std::vector<path_type> paths_to_(index_type index) const {
        if(index == 0) return {path_type{}};
        std::vector<path_type> rv;
        const auto parents = parents_();
        for(const auto& [parent, key] : parents[index])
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
            rv.push_back(m_pimpl_->setting_name(index, key, kind_type::input));
    return rv;
}

CallGraph::input_setting CallGraph::input(const address_type& address) const {
    auto [index, key] = m_pimpl_->setting(address, kind_type::input);
    return m_pimpl_->m_nodes[index].module->module_graph().input(key);
}

CallGraph::submod_setting CallGraph::submod(const address_type& address) const {
    auto [index, key] = m_pimpl_->setting(address, kind_type::submod);
    return m_pimpl_->m_nodes[index].module->module_graph().submod(key);
}

CallGraph::memoization_setting CallGraph::memoization(
  const address_type& address) const {
    auto index = m_pimpl_->node(address);
    return m_pimpl_->m_nodes[index].module->module_graph().memoization();
}

void CallGraph::turn_off_memoization(const address_type& address) {
    m_pimpl_->assert_unlocked();
    auto index = m_pimpl_->node(address);
    m_pimpl_->m_nodes[index].module->m_pimpl_->turn_off_memoization(
      Source::call_graph());
}

void CallGraph::turn_on_memoization(const address_type& address) {
    m_pimpl_->assert_unlocked();
    auto index = m_pimpl_->node(address);
    m_pimpl_->m_nodes[index].module->m_pimpl_->turn_on_memoization(
      Source::call_graph());
}

void CallGraph::split(const address_type& address) {
    m_pimpl_->assert_unlocked();
    auto [parent, key] = m_pimpl_->setting(address, kind_type::submod);
    auto& nodes        = m_pimpl_->m_nodes;
    const auto child   = nodes[parent].children.at(key);

    std::size_t n_parents = 0;
    for(const auto& node : nodes)
        for(const auto& [k, c] : node.children) n_parents += (c == child);
    if(n_parents < 2) return;

    const auto& original = nodes[child];
    detail_::CallGraphPIMPL::Node copy{
      std::make_shared<Module>(*original.module), original.children};
    nodes.push_back(std::move(copy));
    nodes[parent].children.at(key) = nodes.size() - 1;
}

CallGraph::name_list CallGraph::nodes() const {
    name_list rv;
    for(auto index : m_pimpl_->order())
        rv.push_back(m_pimpl_->node_name(index));
    return rv;
}

void CallGraph::lock() { m_pimpl_->lock(); }

bool CallGraph::locked() const noexcept {
    return !m_pimpl_->m_materialized.empty();
}

CallGraph CallGraph::unlocked_copy() const {
    CallGraph rv(*this);
    rv.m_pimpl_->m_materialized.clear();
    return rv;
}

Module& CallGraph::root_module() {
    lock();
    return *m_pimpl_->m_materialized.front();
}

type::result_map CallGraph::run(type::input_map inputs) {
    return root_module().run(std::move(inputs));
}

std::string CallGraph::profile_info() const {
    if(!locked()) return "";
    return m_pimpl_->m_materialized.front()->profile_info();
}

std::pair<Module*, type::key> CallGraph::find_input_(
  const address_type& address) {
    m_pimpl_->assert_unlocked();
    auto [index, key] = m_pimpl_->setting(address, kind_type::input);
    return {m_pimpl_->m_nodes[index].module.get(), key};
}

} // namespace pluginplay
