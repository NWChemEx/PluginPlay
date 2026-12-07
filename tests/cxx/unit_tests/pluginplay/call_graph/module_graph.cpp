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

#include "../catch.hpp"
#include "../examples/writing_a_module.hpp"
#include "../test_common.hpp"
#include <pluginplay/call_graph/module_graph.hpp>
#include <pluginplay/module_manager/module_map.hpp>

using namespace pluginplay;

namespace {

/// The sources of the records of @p setting, from the highest precedence
template<typename T>
std::vector<Source> sources(const Setting<T>& setting) {
    std::vector<Source> rv;
    for(const auto& record : setting.records()) rv.push_back(record.source);
    return rv;
}

/// The values of the records of input @p setting, as doubles
std::vector<double> values(const Setting<ModuleInput>& setting) {
    std::vector<double> rv;
    for(const auto& record : setting.records())
        rv.push_back(record.value->value<double>());
    return rv;
}

} // namespace

TEST_CASE("Source") {
    SECTION("Factories") {
        REQUIRE(Source::developer().kind() == Source::kind_type::developer);
        REQUIRE(Source::plugin("scf").kind() == Source::kind_type::plugin);
        REQUIRE(Source::plugin("scf").name() == "scf");
        REQUIRE(Source::plugin().name().empty());
        REQUIRE(Source::driver("/SCF").kind() == Source::kind_type::driver);
        REQUIRE(Source::driver("/SCF").name() == "/SCF");
        REQUIRE(Source::user().kind() == Source::kind_type::user);
        REQUIRE(Source::user().name().empty());
        REQUIRE(Source::call_graph().kind() == Source::kind_type::call_graph);
    }

    SECTION("Kinds are ordered by precedence") {
        using kind = Source::kind_type;
        REQUIRE(kind::developer < kind::plugin);
        REQUIRE(kind::plugin < kind::driver);
        REQUIRE(kind::driver < kind::user);
        REQUIRE(kind::user < kind::call_graph);
    }

    SECTION("to_string") {
        REQUIRE(Source::developer().to_string() == "developer");
        REQUIRE(Source::plugin("scf").to_string() == "plugin \"scf\"");
        REQUIRE(Source::user().to_string() == "user");
        REQUIRE(Source::call_graph().to_string() == "call graph");
    }

    SECTION("Comparisons") {
        REQUIRE(Source::plugin("a") == Source::plugin("a"));
        REQUIRE(Source::plugin("a") != Source::plugin("b"));
        REQUIRE(Source::plugin("a") != Source::driver("a"));
        REQUIRE(Source::user() == Source::user());
    }
}

TEST_CASE("Setting") {
    SECTION("No records") {
        Setting<int> setting;
        REQUIRE_FALSE(setting.has_value());
        REQUIRE(setting.records().empty());
        REQUIRE_THROWS_AS(setting.value(), std::runtime_error);
        REQUIRE_THROWS_AS(setting.source(), std::runtime_error);
    }

    SECTION("The first record wins") {
        Setting<int>::record_list records{
          {Source::user(), std::make_shared<const int>(2)},
          {Source::developer(), std::make_shared<const int>(1)}};
        Setting<int> setting(records);
        REQUIRE(setting.has_value());
        REQUIRE(setting.value() == 2);
        REQUIRE(setting.source() == Source::user());
        REQUIRE(setting.records().size() == 2);
    }
}

TEST_CASE("ModuleGraph") {
    // Rectangle's inputs are "Dimension 1", "Dimension 2", and "Name", whose
    // developer default is "". Prism has the submodule "area".
    auto rect_mod  = testing::make_module<Rectangle>();
    auto prism_mod = testing::make_module<Prism>();

    SECTION("Only the developer's settings") {
        const auto& graph = rect_mod->module_graph();

        auto name = graph.input("Name");
        REQUIRE(name.source() == Source::developer());
        REQUIRE(name.value().value<std::string>().empty());
        REQUIRE(name.records().size() == 1);

        // The developer gave no default, so there is no value
        REQUIRE_FALSE(graph.input("Dimension 1").has_value());

        REQUIRE_FALSE(prism_mod->module_graph().submod("area").has_value());

        auto memo = graph.memoization();
        REQUIRE(memo.value());
        REQUIRE(memo.source() == Source::developer());
        REQUIRE(graph.memoizes());
        REQUIRE(graph.inputs() == rect_mod->inputs());
    }

    SECTION("The user's value wins and the developer's is kept") {
        rect_mod->change_input("Name", std::string("a rectangle"));
        auto name = rect_mod->module_graph().input("Name");
        REQUIRE(name.source() == Source::user());
        REQUIRE(name.value().value<std::string>() == "a rectangle");
        REQUIRE(sources(name) ==
                std::vector<Source>{Source::user(), Source::developer()});
        REQUIRE(rect_mod->inputs().at("Name").value<std::string>() ==
                "a rectangle");
    }

    SECTION("Precedence does not depend on the order values are set") {
        ModuleMap plugin_map(Source::plugin("p"));
        plugin_map.add_module("Rectangle", rect_mod->unlocked_copy());
        auto mod = plugin_map.at("Rectangle");

        // The user's value is set first, the plugin's second
        mod->change_input("Dimension 1", 2.0);
        plugin_map.change_input("Rectangle", "Dimension 1", 1.0);

        auto dim = mod->module_graph().input("Dimension 1");
        REQUIRE(dim.source() == Source::user());
        REQUIRE(values(dim) == std::vector<double>{2.0, 1.0});
        REQUIRE(sources(dim) ==
                std::vector<Source>{Source::user(), Source::plugin("p")});
        REQUIRE(mod->inputs().at("Dimension 1").value<double>() == 2.0);
    }

    SECTION("A source's new value replaces its old one") {
        rect_mod->change_input("Dimension 1", 1.0);
        rect_mod->change_input("Dimension 1", 3.0);
        auto dim = rect_mod->module_graph().input("Dimension 1");
        REQUIRE(values(dim) == std::vector<double>{3.0});
    }

    SECTION("Of two sources of the same kind, the latest wins") {
        // Copies of a map share its modules, so both maps change one module
        ModuleMap map_a(Source::plugin("a"));
        map_a.add_module("Rectangle", rect_mod->unlocked_copy());
        ModuleMap map_b(map_a);
        map_b.set_source(Source::plugin("b"));
        auto mod = map_a.at("Rectangle");

        map_a.change_input("Rectangle", "Dimension 1", 1.0);
        map_b.change_input("Rectangle", "Dimension 1", 2.0);
        auto dim = mod->module_graph().input("Dimension 1");
        REQUIRE(values(dim) == std::vector<double>{2.0, 1.0});
        REQUIRE(sources(dim) ==
                std::vector<Source>{Source::plugin("b"), Source::plugin("a")});

        map_a.change_input("Rectangle", "Dimension 1", 3.0);
        dim = mod->module_graph().input("Dimension 1");
        REQUIRE(values(dim) == std::vector<double>{3.0, 2.0});
        REQUIRE(mod->inputs().at("Dimension 1").value<double>() == 3.0);
    }

    SECTION("Values that fail the input's checks are not recorded") {
        REQUIRE_THROWS_AS(rect_mod->change_input("Name", 1.0),
                          std::invalid_argument);
        auto name = rect_mod->module_graph().input("Name");
        REQUIRE(name.source() == Source::developer());
    }

    SECTION("References to inputs see new values") {
        const auto& name = rect_mod->inputs().at("Name");
        rect_mod->change_input("Name", std::string("first"));
        rect_mod->change_input("Name", std::string("second"));
        REQUIRE(name.value<std::string>() == "second");
    }

    SECTION("Submodule bindings") {
        prism_mod->change_submod("area", rect_mod);
        auto area = prism_mod->module_graph().submod("area");
        REQUIRE(area.source() == Source::user());
        REQUIRE(&area.value() == rect_mod.get());
        REQUIRE(&prism_mod->submods().at("area").value() == rect_mod.get());

        // A plugin's binding loses to the user's, but is kept
        ModuleMap plugin_map(Source::plugin("p"));
        plugin_map.add_module("Prism", Module(*prism_mod));
        plugin_map.add_module("Rectangle", Module(*rect_mod));
        plugin_map.change_submod("Prism", "area", "Rectangle");
        auto mod  = plugin_map.at("Prism");
        auto copy = mod->module_graph().submod("area");
        REQUIRE(sources(copy) ==
                std::vector<Source>{Source::user(), Source::plugin("p")});
        REQUIRE(&mod->submods().at("area").value() == rect_mod.get());
        REQUIRE(copy.records()[1].value.get() ==
                plugin_map.at("Rectangle").get());

        // A module of the wrong property type is not recorded
        REQUIRE_THROWS_AS(prism_mod->change_submod("area", prism_mod),
                          std::runtime_error);
        REQUIRE(prism_mod->module_graph().submod("area").records().size() == 1);
    }

    SECTION("Memoization") {
        rect_mod->turn_off_memoization();
        auto memo = rect_mod->module_graph().memoization();
        REQUIRE_FALSE(memo.value());
        REQUIRE(memo.source() == Source::user());
        REQUIRE_FALSE(rect_mod->module_graph().memoizes());
        rect_mod->turn_on_memoization();
        REQUIRE(rect_mod->module_graph().memoizes());
        REQUIRE(sources(rect_mod->module_graph().memoization()) ==
                std::vector<Source>{Source::user(), Source::developer()});
    }

    SECTION("Unknown settings") {
        const auto& graph = rect_mod->module_graph();
        REQUIRE_THROWS_AS(graph.input("Not an input"), std::out_of_range);
        REQUIRE_THROWS_AS(graph.submod("Not a submodule"), std::out_of_range);
    }

    SECTION("Copies have the same settings and sources") {
        rect_mod->change_input("Name", std::string("original"));
        prism_mod->change_submod("area", rect_mod);

        Module rect_copy(*rect_mod);
        Module prism_copy(*prism_mod);
        REQUIRE(rect_copy.module_graph() == rect_mod->module_graph());
        REQUIRE(sources(rect_copy.module_graph().input("Name")) ==
                sources(rect_mod->module_graph().input("Name")));

        // The copy links to the same module below it
        REQUIRE(&prism_copy.submods().at("area").value() == rect_mod.get());

        // Changing the copy does not change the original
        rect_copy.change_input("Name", std::string("copy"));
        REQUIRE(rect_mod->inputs().at("Name").value<std::string>() ==
                "original");
        REQUIRE(rect_copy.module_graph() != rect_mod->module_graph());
    }
}
