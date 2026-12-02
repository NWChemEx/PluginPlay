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

#include "detail_/module_pimpl.hpp"
#include <algorithm>
#include <pluginplay/call_graph/call_graph_class.hpp>
#include <pluginplay/call_graph/call_graph_request.hpp>
#include <pluginplay/module/module_class.hpp>
#include <set>
#include <utilities/printing/demangler.hpp>
#include <utility>

namespace pluginplay {
using pimpl = detail_::ModulePIMPL;

namespace {

/// Is @p mod, or a module below it, a driver?
bool reaches_driver(const Module& mod, std::set<const Module*>& visited) {
    if(!visited.insert(&mod).second) return false;
    if(mod.is_driver()) return true;
    for(const auto& [key, request] : mod.submods())
        if(request.has_module() && reaches_driver(request.value(), visited))
            return true;
    return false;
}

} // namespace

//-----------------------Ctors and Dtor-----------------------------------------

Module::Module() : m_pimpl_(std::make_unique<pimpl>()) {}

Module::Module(const Module& rhs) :
  m_pimpl_(std::make_unique<pimpl>(*rhs.m_pimpl_)), m_name_(rhs.m_name_) {}

Module& Module::operator=(const Module& rhs) {
    std::make_unique<detail_::ModulePIMPL>(*rhs.m_pimpl_).swap(m_pimpl_);
    if(rhs.has_name()) m_name_ = rhs.m_name_;
    return *this;
}

Module::Module(Module&& rhs) noexcept = default;

Module& Module::operator=(Module&& rhs) noexcept = default;

Module::Module(std::unique_ptr<ModuleBase> ptr) :
  Module(std::make_unique<pimpl>(std::move(ptr), nullptr)) {}

Module::Module(pimpl_ptr pimpl) noexcept : m_pimpl_(std::move(pimpl)) {}

Module::~Module() noexcept = default;

//--------------------------Inquirers-------------------------------------------

bool Module::has_module() const noexcept { return m_pimpl_->has_module(); }

bool Module::has_description() const { return m_pimpl_->has_description(); }

bool Module::locked() const noexcept { return m_pimpl_->locked(); }

typename Module::not_ready_type Module::list_not_ready(
  const type::input_map& inputs) const {
    return m_pimpl_->not_set(inputs);
}

bool Module::ready(const type::input_map& inps) const {
    return m_pimpl_->ready(inps);
}

void Module::reset_cache() { m_pimpl_->reset_cache(); }

void Module::reset_internal_cache() { m_pimpl_->reset_internal_cache(); }

bool Module::is_memoizable() const { return m_pimpl_->is_memoizable(); }

//--------------------Setters--------------------------------------------------

void Module::turn_on_memoization() { m_pimpl_->turn_on_memoization(); }

void Module::turn_off_memoization() { m_pimpl_->turn_off_memoization(); }

void Module::lock() { m_pimpl_->lock(); }

bool Module::is_driver() const { return m_pimpl_->is_driver(); }

CallGraphRequest& Module::call_graph_request() {
    const auto& rv = std::as_const(*this).call_graph_request();
    assert_not_locked_();
    return const_cast<CallGraphRequest&>(rv);
}

const CallGraphRequest& Module::call_graph_request() const {
    if(!is_driver()) {
        std::string msg = " is not a driver, so it has no call graph request";
        throw std::runtime_error(
          (has_name() ? "Module \"" + get_name() + "\"" : "Unnamed module") +
          msg);
    }
    return m_pimpl_->user_request();
}

typename Module::inactive_list Module::inactive_settings() const {
    return m_pimpl_->inactive_settings();
}

void Module::change_submod(type::key key, std::shared_ptr<Module> new_module) {
    change_submod_(std::move(key), std::move(new_module), Source::user());
}

void Module::change_submod_(type::key key, std::shared_ptr<Module> new_module,
                            Source source) {
    assert_not_locked_();
    if(!submods().count(key)) {
        std::string msg = " does not have submodule \"" + key + "\"";
        if(has_name())
            msg = "Module \"" + get_name() + "\"" + msg;
        else
            msg = "Unnamed module" + msg;
        throw std::out_of_range(msg);
    }
    m_pimpl_->change_submod(key, std::move(new_module), std::move(source));
}

//-------------------------------Getters----------------------------------------
const type::result_map& Module::results() const { return m_pimpl_->results(); }

const type::input_map& Module::inputs() const { return m_pimpl_->inputs(); }

const type::submodule_map& Module::submods() const {
    return m_pimpl_->submods();
}

const ModuleGraph& Module::module_graph() const { return m_pimpl_->graph(); }
const std::set<type::rtti>& Module::property_types() const {
    return m_pimpl_->property_types();
}

const std::set<std::string>& Module::python_property_types() const {
    return m_pimpl_->python_property_types();
}

type::result_map Module::run(type::input_map ps) {
    std::set<const Module*> visited;
    // TODO: Run drivers through the CallGraph too, once it supports them
    if(!has_module() || locked() || reaches_driver(*this, visited))
        return m_pimpl_->run(std::move(ps));

    auto call_graph = std::make_shared<CallGraph>(*this);
    auto rv         = call_graph->run(std::move(ps));
    m_pimpl_->set_last_run(std::move(call_graph));
    return rv;
}

bool Module::operator==(const Module& rhs) const {
    return (*m_pimpl_ == *rhs.m_pimpl_) && (m_name_ == rhs.m_name_);
}

const type::description& Module::description() const {
    return m_pimpl_->description();
}

const std::vector<type::description>& Module::citations() const {
    return m_pimpl_->citations();
}

std::string Module::profile_info() const { return m_pimpl_->profile_info(); }

typename Module::uuid_type Module::uuid() const {
    if(!m_pimpl_) return uuid_type{};
    return m_pimpl_->uuid();
}

typename Module::submod_uuid_map Module::submod_uuids() const {
    if(!m_pimpl_) return submod_uuid_map{};
    return m_pimpl_->submod_uuids();
}

//--------------------------- Private Members --------------------------------/

void Module::unlock_() { m_pimpl_->unlock(); }

void Module::set_input_(const type::key& key, ModuleInput input,
                        Source source) {
    m_pimpl_->change_input(key, std::move(input), std::move(source));
}

void Module::add_property_type_(pluginplay::type::rtti prop_type) {
    m_pimpl_->property_types().insert(prop_type);
}

void Module::check_property_type_(type::rtti prop_type) {
    bool suitable =
      std::any_of(property_types().begin(), property_types().end(),
                  [&prop_type](const auto& m_prop_type) {
                      return type::rtti_equal(prop_type, m_prop_type);
                  });
    if(suitable) return;

    std::string msg = "Module does not satisfy property type ";
    msg += utilities::printing::Demangler::demangle(prop_type);
    throw std::runtime_error(msg);
}

void Module::check_python_property_type_(const std::string& name) {
    if(python_property_types().count(name)) return;

    std::string msg =
      "Module does not satisfy Python-only property type \"" + name + "\"";
    throw std::runtime_error(msg);
}

std::string print_not_ready(const Module& mod, const type::input_map& ps,
                            const std::string& indent) {
    std::string rv      = "";
    auto not_readies    = mod.list_not_ready(ps);
    std::string indent2 = "  " + indent;
    for(const auto& [desc, not_ready_items] : not_readies) {
        rv += indent + desc + " that are not ready:\n";
        for(const auto& not_ready_item : not_ready_items) {
            if(desc != "Submodules") {
                rv += indent2 + not_ready_item + "\n";
            } else {
                auto submod = mod.submods().at(not_ready_item);
                rv += indent2 + not_ready_item;
                if(!submod.has_module()) {
                    rv += " is not set.\n";
                } else { // It's set, so recurse to find out why it's not ready
                    rv += ":\n";
                    rv += print_not_ready(submod.value(), type::input_map{},
                                          indent2 + "  ");
                }
            }
        }
    }
    return rv;
}

} // namespace pluginplay
