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

#include "detail_/module_graph_pimpl.hpp"
#include <algorithm>
#include <pluginplay/module/module_base.hpp>
#include <pluginplay/module/module_class.hpp>
#include <stdexcept>
#include <tuple>

namespace pluginplay {
namespace detail_ {
namespace {

/// Pointers to @p records, from the highest precedence to the lowest
template<typename T>
auto ranked(const ModuleGraphPIMPL::record_list<T>& records) {
    // Latest first, so that a stable sort by kind ranks later values of the
    // same kind higher
    std::vector<const std::pair<Source, T>*> rv;
    for(auto itr = records.rbegin(); itr != records.rend(); ++itr)
        rv.push_back(&*itr);
    std::stable_sort(rv.begin(), rv.end(),
                     [](const auto* lhs, const auto* rhs) {
                         return lhs->first.kind() > rhs->first.kind();
                     });
    return rv;
}

/// Replaces the value @p source set in @p records with @p value
template<typename T>
void set_record(ModuleGraphPIMPL::record_list<T>& records, Source source,
                T value) {
    auto is_source = [&](const auto& record) { return record.first == source; };
    records.erase(std::remove_if(records.begin(), records.end(), is_source),
                  records.end());
    records.emplace_back(std::move(source), std::move(value));
}

/// Renames @p from to @p to in @p records
template<typename T>
void rename(ModuleGraphPIMPL::record_list<T>& records, const Source& from,
            const Source& to) noexcept {
    for(auto& record : records)
        if(record.first == from) record.first = to;
}

std::string no_input(const type::key& key) {
    return "Module has no input \"" + key + "\"";
}

std::string no_submod(const type::key& key) {
    return "Module has no submodule \"" + key + "\"";
}

} // namespace

ModuleGraphPIMPL::ModuleGraphPIMPL(base_pointer base) :
  m_base(std::move(base)) {
    if(!m_base)
        throw std::invalid_argument(
          "A ModuleGraph needs the implementation of its module");
    for(const auto& [key, input] : m_base->inputs())
        m_inputs.emplace(key, input.cref_clone());
    m_submods = m_base->submods();
}

ModuleGraphPIMPL::ModuleGraphPIMPL(const ModuleGraphPIMPL& other) :
  m_base(other.m_base),
  m_submods(other.m_submods),
  m_memoizes(other.m_memoizes),
  m_input_records_(other.m_input_records_),
  m_submod_records_(other.m_submod_records_),
  m_memoization_records_(other.m_memoization_records_) {
    // Refer to the shared records rather than copying other's values
    for(const auto& [key, input] : other.m_inputs) {
        m_inputs.emplace(key, ModuleInput{});
        sync_input_(key);
    }
}

void ModuleGraphPIMPL::change_input(const type::key& key, ModuleInput input,
                                    Source source) {
    auto itr = m_inputs.find(key);
    if(itr == m_inputs.end()) throw std::out_of_range(no_input(key));

    auto& slot   = m_input_records_[key];
    auto records = slot;
    set_record(
      records, std::move(source),
      input_pointer(std::make_shared<const ModuleInput>(std::move(input))));

    // Refer to the new winner before the old records are released
    auto winner = ranked(records).front()->second->cref_clone();
    itr->second = std::move(winner);
    slot        = std::move(records);
}

void ModuleGraphPIMPL::change_submod(const type::key& key,
                                     module_pointer submod, Source source) {
    auto itr = m_submods.find(key);
    if(itr == m_submods.end()) throw std::out_of_range(no_submod(key));

    // Checks that submod satisfies the property type, even if it loses
    auto request = itr->second;
    request.change(submod);

    auto& slot   = m_submod_records_[key];
    auto records = slot;
    set_record(records, std::move(source), std::move(submod));

    const auto& winner = ranked(records).front()->second;
    if(winner.get() != &request.value()) request.change(winner);
    itr->second = std::move(request);
    slot        = std::move(records);
}

void ModuleGraphPIMPL::set_memoization(bool on, Source source) {
    set_record(m_memoization_records_, std::move(source), on);
    m_memoizes = ranked(m_memoization_records_).front()->second;
}

void ModuleGraphPIMPL::rename_source(const Source& from,
                                     const Source& to) noexcept {
    for(auto& [key, records] : m_input_records_) rename(records, from, to);
    for(auto& [key, records] : m_submod_records_) rename(records, from, to);
    rename(m_memoization_records_, from, to);
}

ModuleGraph::input_setting ModuleGraphPIMPL::input(const type::key& key) const {
    if(!m_inputs.count(key)) throw std::out_of_range(no_input(key));

    ModuleGraph::input_setting::record_list rv;
    auto itr = m_input_records_.find(key);
    if(itr != m_input_records_.end())
        for(const auto* record : ranked(itr->second))
            rv.push_back({record->first, record->second});

    const auto& developer = m_base->inputs().at(key);
    if(developer.has_value())
        rv.push_back({Source::developer(), input_pointer(m_base, &developer)});
    return ModuleGraph::input_setting(std::move(rv));
}

ModuleGraph::submod_setting ModuleGraphPIMPL::submod(
  const type::key& key) const {
    if(!m_submods.count(key)) throw std::out_of_range(no_submod(key));

    ModuleGraph::submod_setting::record_list rv;
    auto itr = m_submod_records_.find(key);
    if(itr != m_submod_records_.end())
        for(const auto* record : ranked(itr->second))
            rv.push_back({record->first, record->second});
    return ModuleGraph::submod_setting(std::move(rv));
}

ModuleGraph::memoization_setting ModuleGraphPIMPL::memoization() const {
    ModuleGraph::memoization_setting::record_list rv;
    for(const auto* record : ranked(m_memoization_records_))
        rv.push_back(
          {record->first, std::make_shared<const bool>(record->second)});
    rv.push_back({Source::developer(), std::make_shared<const bool>(true)});
    return ModuleGraph::memoization_setting(std::move(rv));
}

bool ModuleGraphPIMPL::operator==(const ModuleGraphPIMPL& rhs) const {
    if(std::tie(m_inputs, m_submods, m_memoizes) !=
       std::tie(rhs.m_inputs, rhs.m_submods, rhs.m_memoizes))
        return false;
    return *m_base == *rhs.m_base;
}

void ModuleGraphPIMPL::sync_input_(const type::key& key) {
    auto itr = m_input_records_.find(key);
    if(itr == m_input_records_.end() || itr->second.empty())
        m_inputs.at(key) = m_base->inputs().at(key).cref_clone();
    else
        m_inputs.at(key) = ranked(itr->second).front()->second->cref_clone();
}

} // namespace detail_

ModuleGraph::ModuleGraph(base_pointer base) :
  m_pimpl_(std::make_unique<pimpl_type>(std::move(base))) {}

ModuleGraph::ModuleGraph(const ModuleGraph& other) :
  m_pimpl_(std::make_unique<pimpl_type>(*other.m_pimpl_)) {}

ModuleGraph::ModuleGraph(ModuleGraph&& other) noexcept = default;

ModuleGraph& ModuleGraph::operator=(const ModuleGraph& rhs) {
    if(this != &rhs) ModuleGraph(rhs).m_pimpl_.swap(m_pimpl_);
    return *this;
}

ModuleGraph& ModuleGraph::operator=(ModuleGraph&& rhs) noexcept = default;

ModuleGraph::~ModuleGraph() noexcept = default;

const type::input_map& ModuleGraph::inputs() const noexcept {
    return m_pimpl_->m_inputs;
}

const type::submodule_map& ModuleGraph::submods() const noexcept {
    return m_pimpl_->m_submods;
}

bool ModuleGraph::memoizes() const noexcept { return m_pimpl_->m_memoizes; }

ModuleGraph::input_setting ModuleGraph::input(const type::key& key) const {
    return m_pimpl_->input(key);
}

ModuleGraph::submod_setting ModuleGraph::submod(const type::key& key) const {
    return m_pimpl_->submod(key);
}

ModuleGraph::memoization_setting ModuleGraph::memoization() const {
    return m_pimpl_->memoization();
}

bool ModuleGraph::operator==(const ModuleGraph& rhs) const {
    return *m_pimpl_ == *rhs.m_pimpl_;
}

} // namespace pluginplay
