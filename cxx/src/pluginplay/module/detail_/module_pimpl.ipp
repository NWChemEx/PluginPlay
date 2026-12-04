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

// This file meant only for inclusion from module_pimpl.hpp

namespace pluginplay::detail_ {

inline ModulePIMPL::ModulePIMPL(base_ptr base, cache_ptr cache) :
  m_base_(base),
  m_cache_(cache),
  m_graph_(base ? std::make_shared<ModuleGraph>(base) : nullptr),
  m_property_types_(base ? base->property_types() : std::set<type::rtti>{}),
  m_python_property_types_(base ? base->python_property_types() :
                                  std::set<std::string>{}) {}

inline ModulePIMPL::ModulePIMPL(const ModulePIMPL& rhs) :
  m_locked_(rhs.m_locked_),
  m_base_(rhs.m_base_),
  m_cache_(rhs.m_cache_),
  // Copies the settings, with their sources
  m_graph_(rhs.m_graph_ ? std::make_shared<ModuleGraph>(*rhs.m_graph_) :
                          nullptr),
  m_property_types_(rhs.m_property_types_),
  m_python_property_types_(rhs.m_python_property_types_),
  m_timer_(rhs.m_timer_),
  m_fingerprints_(rhs.m_fingerprints_),
  m_fingerprint_(rhs.m_fingerprint_),
  m_mm_(rhs.m_mm_) {}

inline ModulePIMPL& ModulePIMPL::operator=(const ModulePIMPL& rhs) {
    if(this != &rhs) *this = ModulePIMPL(rhs);
    return *this;
}

inline bool ModulePIMPL::has_description() const {
    assert_mod_();
    return m_base_->has_description();
}

inline auto ModulePIMPL::not_set(const type::input_map& in_inputs) const {
    assert_mod_();
    not_set_type probs;

    // This is all of the not ready inputs
    auto in_probs = not_set_guts_(graph_().m_inputs);

    // Now pull out those set by the property type
    for(const auto& [k, v] : in_inputs)
        if(in_probs.count(k)) in_probs.erase(k);
    if(!in_probs.empty()) probs.emplace("Inputs", std::move(in_probs));

    auto submod_probs = not_set_guts_(graph_().m_submods);
    if(!submod_probs.empty())
        probs.emplace("Submodules", std::move(submod_probs));
    return probs;
}

inline bool ModulePIMPL::ready(const type::input_map& inps) const {
    auto errors = not_set(inps);
    return errors.empty();
}

inline const auto& ModulePIMPL::results() const {
    assert_mod_();
    return m_base_->results();
}

inline auto& ModulePIMPL::inputs() const {
    assert_mod_();
    return std::as_const(graph_().m_inputs);
}

inline auto& ModulePIMPL::submods() {
    assert_mod_();
    return graph_().m_submods;
}

inline auto& ModulePIMPL::submods() const {
    assert_mod_();
    return std::as_const(graph_().m_submods);
}

inline void ModulePIMPL::change_input(const type::key& key, ModuleInput input,
                                      Source source) {
    assert_mod_();
    graph_().change_input(key, std::move(input), std::move(source));
}

inline void ModulePIMPL::change_submod(const type::key& key, module_ptr submod,
                                       Source source) {
    assert_mod_();
    graph_().change_submod(key, std::move(submod), std::move(source));
}

inline void ModulePIMPL::bind_materialized(const type::key& key,
                                           module_ptr submod) {
    assert_mod_();
    auto& request = graph_().m_submods.at(key);
    request.change(std::move(submod));
    m_fingerprint_.reset();
}

inline const ModuleGraph& ModulePIMPL::graph() const {
    assert_mod_();
    return *m_graph_;
}

inline void ModulePIMPL::rename_source(const Source& from,
                                       const Source& to) noexcept {
    if(m_graph_) graph_().rename_source(from, to);
}

inline auto& ModulePIMPL::property_types() {
    assert_mod_();
    return m_property_types_;
}

inline auto& ModulePIMPL::property_types() const {
    assert_mod_();
    return m_property_types_;
}

inline auto& ModulePIMPL::python_property_types() {
    assert_mod_();
    return m_python_property_types_;
}

inline auto& ModulePIMPL::python_property_types() const {
    assert_mod_();
    return m_python_property_types_;
}

inline auto& ModulePIMPL::description() const {
    assert_mod_();
    return m_base_->get_desc();
}

inline auto& ModulePIMPL::citations() const {
    assert_mod_();
    return m_base_->citations();
}

inline bool ModulePIMPL::is_memoizable() const {
    assert_mod_();
    if(!m_base_->has_uuid()) return false;
    auto memoizable = memoizes();
    for(const auto& [k, v] : submods()) {
        memoizable = v.value().is_memoizable() && memoizable;
    }
    return memoizable;
}

inline bool ModulePIMPL::is_cached(const type::input_map& in_inputs) {
    if(!m_cache_) return false;
    auto ps = cache_key_(merge_inputs_(in_inputs));
    return m_cache_->count(ps);
}

inline void ModulePIMPL::attach(runtime_ptr runtime, const mm_cache_ptr& caches,
                                const type::key& cache_key,
                                fingerprint_table_ptr fingerprints,
                                mm_handle mm) {
    assert_mod_();
    if(fingerprints) m_fingerprints_ = std::move(fingerprints);
    if(mm) m_mm_ = std::move(mm);
    m_base_->set_runtime(runtime);
    if(!m_base_->has_uuid()) m_base_->set_uuid(utility::generate_uuid());
    if(!caches) return;
    m_base_->set_cache(caches->get_or_make_user_cache(m_base_->uuid()));
    m_cache_ = caches->get_or_make_module_cache(cache_key);
}

inline void ModulePIMPL::reset_cache() {
    if(m_cache_) m_cache_->clear();
}

inline void ModulePIMPL::reset_internal_cache() {
    assert_mod_();
    m_base_->reset_internal_cache();
}

inline void ModulePIMPL::turn_off_memoization(Source source) {
    assert_mod_();
    graph_().set_memoization(false, std::move(source));
}

inline void ModulePIMPL::turn_on_memoization(Source source) {
    assert_mod_();
    graph_().set_memoization(true, std::move(source));
}

inline std::string ModulePIMPL::profile_info() const {
    if(m_last_run_) return m_last_run_->profile_info();
    std::stringstream ss;
    ss << m_timer_;
    std::string tab("  ");
    if(!m_graph_) return ss.str();
    for(auto [key, submod] : graph_().m_submods) {
        ss << tab << key << std::endl;
        auto submod_prof_info = submod.value().profile_info();
        std::stringstream ss2(submod_prof_info);
        std::string token;
        while(std::getline(ss2, token, '\n'))
            ss << tab << tab << token << std::endl;
    }
    return ss.str();
}

inline auto ModulePIMPL::run(type::input_map ps) {
    auto time_now = time_stamp();
    m_timer_.reset();
    assert_mod_();

    // Check the inputs we were just given
    for(const auto& [k, v] : ps)
        if(!v.ready()) throw std::runtime_error("Inputs are not ready");

    // Merge with bound and see if we are ready
    if(!ready(ps)) {
        // Make a dummy module with this PIMPL so we can print out why it's not
        // ready.
        Module dummy(std::make_unique<ModulePIMPL>(*this));
        throw std::runtime_error(print_not_ready(dummy, ps));
    }

    lock();

    ps = merge_inputs_(std::move(ps));

    if(!m_cache_ || !is_memoizable()) {
        auto rv = m_base_->run(ps, submods());
        m_timer_.record(time_now);
        return rv;
    }

    ps = cache_key_(std::move(ps));
    if(m_cache_->count(ps)) {
        m_timer_.record(time_now);
        return m_cache_->uncache(ps);
    }

    // not there so run
    auto rv = m_base_->run(ps, submods());

    // cache result
    m_cache_->cache(ps, std::move(rv));
    m_timer_.record(time_now);
    return m_cache_->uncache(ps);
}

inline bool ModulePIMPL::operator==(const ModulePIMPL& rhs) const {
    if(has_module() != rhs.has_module()) return false;
    if(locked() != rhs.locked()) return false;
    if(!has_module()) return true;

    if(std::tie(inputs(), submods(), property_types(),
                python_property_types()) !=
       std::tie(rhs.inputs(), rhs.submods(), rhs.property_types(),
                rhs.python_property_types()))
        return false;
    return (*m_base_ == *rhs.m_base_);
}

inline typename ModulePIMPL::rtti_type ModulePIMPL::type() const {
    assert_mod_();
    return m_base_->type();
}

inline typename ModulePIMPL::uuid_type ModulePIMPL::uuid() const {
    assert_mod_();
    return m_base_->uuid();
}

inline typename ModulePIMPL::submod_uuid_map ModulePIMPL::submod_uuids() const {
    submod_uuid_map rv;
    for(const auto& [k, v] : submods()) {
        // Prepend the submodule key to each of its submodules' keys
        // N.B. This essentially scopes the sub submodule keys
        for(const auto& [sub_k, sub_v] : v.submod_uuids()) {
            rv.emplace(k + ":" + sub_k, sub_v);
        }
        rv.emplace(k, v.uuid());
    }
    return rv;
}

inline type::input_map ModulePIMPL::merge_inputs_(
  type::input_map in_inputs) const {
    for(const auto& [k, v] : inputs())
        if(!in_inputs.count(k)) in_inputs[k] = v;
    return in_inputs;
}

inline type::input_map ModulePIMPL::cache_key_(type::input_map inputs) const {
    // TODO: It probably makes sense to create an Input class which tracks this
    //       and allows using submods as inputs
    // The fingerprints identify the state of everything below each submodule
    submod_uuid_map fingerprints;
    for(const auto& [k, v] : submods())
        fingerprints.emplace(
          k, v.has_module() ? v.value().m_pimpl_->fingerprint() : "");

    std::string submod_key = "__PLUGIN_PLAY__ SUBMOD KEYS __PLUGIN_PLAY__";
    ModuleInput temp;
    temp.set_type<submod_uuid_map>();
    temp.change(std::move(fingerprints));
    inputs.emplace(submod_key, temp);
    return inputs;
}

inline void ModulePIMPL::lock() {
    if(m_graph_)
        for(auto& [k, v] : graph_().m_submods) v.lock();
    m_locked_ = true;
}

inline void ModulePIMPL::unlock() noexcept {
    m_fingerprint_.reset();
    m_locked_ = false;
}

// -----------------------------------------------------------------------------
// -- Drivers
// -----------------------------------------------------------------------------

inline bool ModulePIMPL::is_driver() const {
    assert_mod_();
    return dynamic_cast<const DriverBase*>(m_base_.get()) != nullptr;
}

inline const CallGraphRequest& ModulePIMPL::developer_request() const {
    assert_mod_();
    return m_base_->call_graph_request();
}

inline ModulePIMPL::fingerprint_type ModulePIMPL::fingerprint() const {
    bool is_final = false;
    return fingerprint_(is_final);
}

inline ModulePIMPL::fingerprint_type ModulePIMPL::fingerprint_(
  bool& is_final) const {
    if(m_fingerprint_) {
        is_final = true;
        return *m_fingerprint_;
    }
    assert_mod_();

    const auto impl = m_base_->has_uuid() ? m_base_->uuid() : type().name();
    FingerprintTable::Key key{impl, memoizes(), {}};
    is_final = m_locked_;
    for(const auto& [k, v] : submods()) {
        if(!v.has_module()) {
            key.submods.emplace(k, "");
            is_final = false;
            continue;
        }
        bool child_is_final = false;
        key.submods.emplace(k,
                            v.value().m_pimpl_->fingerprint_(child_is_final));
        is_final = is_final && child_is_final;
    }

    auto rv = fingerprint_table()->intern(std::move(key), inputs());
    if(is_final) m_fingerprint_ = rv;
    return rv;
}

template<typename T>
std::set<type::key> ModulePIMPL::not_set_guts_(T&& map) const {
    std::set<type::key> probs;
    for(const auto& [k, v] : map)
        if(!v.ready()) probs.insert(k);
    return probs;
}

inline void ModulePIMPL::assert_mod_() const {
    if(has_module()) return;
    throw std::runtime_error("Module does not contain an implementation");
}

} // namespace pluginplay::detail_
