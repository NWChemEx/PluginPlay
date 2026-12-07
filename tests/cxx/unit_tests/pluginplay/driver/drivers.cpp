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
#include "driver_test_modules.hpp"
#include <algorithm>

using namespace testing::drivers;
using pluginplay::QualifiedKey;
using pluginplay::Source;
using name_list = pluginplay::CallGraph::name_list;

TEST_CASE("Module: driver API") {
    auto mm = make_mm();

    SECTION("is_driver") {
        REQUIRE(mm.at("X driver").is_driver());
        REQUIRE_FALSE(mm.at("Wrapper").is_driver());
    }

    SECTION("The developer's request") {
        XDriver base;
        const auto& requests = base.call_graph_request().requests();
        REQUIRE(requests.size() == 1);
        REQUIRE(requests[0].source_key() == "x");
        REQUIRE(requests[0].module_key() == QualifiedKey("Leaf"));
        REQUIRE(base.call_graph_request().submod_defaults().at("root") ==
                QualifiedKey("Wrapper"));
        REQUIRE(Leaf{}.call_graph_request().empty());
    }
}

TEST_CASE("Drivers: running") {
    auto mm = make_mm();

    SECTION("Through the ModuleManager") { REQUIRE(run(mm, "X driver") == 2); }

    SECTION("Directly") { REQUIRE(mm.at("X driver").run_as<Value>() == 2); }

    SECTION("Outside of a ModuleManager, requests can not be resolved") {
        pluginplay::Module driver(std::make_unique<XDriver>());
        driver.change_submod("root", mm.at("Wrapper").shared_from_this());
        REQUIRE_THROWS_AS(driver.run_as<Value>(), std::runtime_error);
    }
}

TEST_CASE("Drivers: forwarding an input") {
    auto mm = make_mm();
    mm.copy_module("X driver", "X driver 5");
    mm.change_input("X driver 5", "x", 5);
    REQUIRE(run(mm, "X driver 5") == 6);
    REQUIRE(mm.resolve("X driver 5").inactive_settings().empty());

    SECTION("The ModuleManager's modules are not changed") {
        REQUIRE(mm.at("Leaf").inputs().at("x").value<int>() == 1);
        // N.B. "Wrapper" shares its cache with the driver's copy of it, so
        // this fails if memoization can not tell them apart
        REQUIRE(run(mm, "Wrapper") == 2);
    }

    SECTION("Running the driver locks no module") {
        REQUIRE_FALSE(mm.at("X driver 5").locked());
        REQUIRE_FALSE(mm.at("Leaf").locked());
        REQUIRE_FALSE(mm.at("Wrapper").locked());
    }

    SECTION("Copies of a driver") {
        mm.copy_module("X driver 5", "X driver 10");
        mm.change_input("X driver 10", "x", 10);
        REQUIRE(run(mm, "X driver 10") == 11);
        REQUIRE(run(mm, "X driver 5") == 6);
    }

    SECTION("A module bound in two places") {
        auto mm2 = make_mm();
        mm2.change_submod("Adder", "b", "Leaf");
        mm2.change_input("X driver", "x", 5);
        REQUIRE(run(mm2, "X driver") == 10);
    }

    SECTION("The driver's request is recorded with the driver source") {
        auto cg = mm.resolve("X driver 5");
        auto x  = cg.input("a/x");
        REQUIRE(x.value().value<int>() == 5);
        REQUIRE(x.source() == Source::driver("/"));
    }
}

TEST_CASE("Drivers: settings with no effect") {
    auto mm = make_mm();
    // The user swaps out the module whose input the driver sets
    mm.change_submod("X driver", "root", "Other leaf");

    SECTION("Inactive settings are recorded") {
        auto cg = mm.resolve("X driver");
        REQUIRE(cg.run_as<Value>() == 1);
        REQUIRE(cg.inactive_settings() ==
                name_list{"\"X driver\": forwarding input \"x\" to \"Leaf\"'s "
                          "input \"x\" has no effect because \"Leaf\" is not "
                          "in the call graph"});
    }

    SECTION("Required settings throw") {
        mm.change_submod("Required X driver", "root", "Other leaf");
        REQUIRE_THROWS_AS(mm.resolve("Required X driver"), std::runtime_error);
        REQUIRE_THROWS_AS(run(mm, "Required X driver"), std::runtime_error);
    }

    SECTION("A module whose plugin is not loaded") {
        auto cg = mm.resolve("Not loaded driver");
        REQUIRE(cg.run_as<Value>() == 2);
        auto inactive = cg.inactive_settings();
        REQUIRE(inactive.size() == 1);
        REQUIRE(inactive[0].find("plugin \"Not loaded\" is not loaded") !=
                std::string::npos);
    }

    SECTION("A module removed by another setting") {
        auto cg = mm.resolve("Cut-off driver");
        REQUIRE(cg.run_as<Value>() == 1);
        REQUIRE(cg.inactive_settings() ==
                name_list{"\"Cut-off driver\": forwarding input \"offset\" to "
                          "\"Adder\"'s input \"offset\" has no effect because "
                          "\"Adder\" was removed from the call graph by "
                          "another setting"});
    }
}

TEST_CASE("Drivers: errors") {
    auto mm = make_mm();

    SECTION("Unknown module") {
        REQUIRE_THROWS_AS(mm.resolve("Unknown module driver"),
                          std::out_of_range);
    }

    SECTION("Unknown input of a module in the call graph") {
        REQUIRE_THROWS_AS(run(mm, "Unknown input driver"), std::out_of_range);
    }

    SECTION("Two keys for the same module") {
        REQUIRE_THROWS_AS(run(mm, "Same module driver"), std::invalid_argument);
    }

    SECTION("Forwarding an input of a property type") {
        // N.B. The driver learns "x" is an input of a property type after it
        // forwards it, so only resolving the requests can catch it
        mm.add_module<LatePTInputDriver>("Late PT input driver");
        REQUIRE_THROWS_AS(run(mm, "Late PT input driver"),
                          std::invalid_argument);
    }

    SECTION("A failed run leaves the driver usable") {
        // "b" has no default, so the driver is not ready
        REQUIRE_THROWS_AS(run(mm, "Submod driver"), std::runtime_error);
        REQUIRE_FALSE(mm.at("Submod driver").locked());
        mm.copy_module("Leaf", "Ten");
        mm.change_input("Ten", "x", 10);
        mm.change_submod("Submod driver", "b", "Ten");
        REQUIRE(run(mm, "Submod driver") == 11);
    }
}

TEST_CASE("Drivers: one owner per target") {
    using pluginplay::DriverBase;

    struct TwoTargets : DriverBase {
        TwoTargets() : DriverBase(this) {
            add_input<int>("x").set_target("Leaf", "x");
            add_input<int>("y").set_target("Leaf", "x");
        }
        result_map_type run_(input_map_type,
                             submodule_map_type) const override {
            return results();
        }
    };

    struct TargetAndChain : DriverBase {
        TargetAndChain() : DriverBase(this) {
            add_input<int>("x").set_target("Leaf", "x");
            add_input<bool>("flag");
            when("flag", true).set_input("Leaf", "x", 2);
        }
        result_map_type run_(input_map_type,
                             submodule_map_type) const override {
            return results();
        }
    };

    struct OneChain : DriverBase {
        OneChain() : DriverBase(this) {
            add_input<bool>("flag");
            when("flag", true)
              .set_input("Leaf", "x", 2)
              .otherwise()
              .set_input("Leaf", "x", 3);
        }
        result_map_type run_(input_map_type,
                             submodule_map_type) const override {
            return results();
        }
    };

    REQUIRE_THROWS_AS(TwoTargets{}, std::invalid_argument);
    REQUIRE_THROWS_AS(TargetAndChain{}, std::invalid_argument);
    REQUIRE_NOTHROW(OneChain{});
}

TEST_CASE("Drivers: conditional wiring") {
    auto mm = make_mm();

    SECTION("First branch") {
        auto cg = mm.resolve("Chain driver");
        REQUIRE(cg.run_as<Value>() == 2);
        REQUIRE(cg.inactive_settings().empty());
    }

    SECTION("Second branch forwards an input") {
        mm.change_input("Chain driver", "mode", std::string("double"));
        mm.change_input("Chain driver", "offset", 10);
        REQUIRE(run(mm, "Chain driver") == 12);
    }

    SECTION("Final branch") {
        mm.change_input("Chain driver", "mode", std::string("other"));
        REQUIRE(run(mm, "Chain driver") == 102);
    }

    SECTION("Changing an input switches the branch at once") {
        auto cg = mm.resolve("Chain driver");
        // "Leaf" is bound to "b" only in the second branch
        REQUIRE(cg.nodes() == name_list{"/", "root", "inner", "a", "b"});
        cg.change_input("mode", std::string("double"));
        cg.change_input("offset", 10);
        // "Leaf" is bound to "a" and "b" now, so it is one node
        REQUIRE(cg.nodes() == name_list{"/", "root", "inner", "a"});
        REQUIRE(cg.run_as<Value>() == 12);
    }

    SECTION("Changed inputs only forwarded by branches not taken") {
        mm.change_input("Chain driver", "offset", 10);
        auto cg = mm.resolve("Chain driver");
        REQUIRE(cg.run_as<Value>() == 2);
        REQUIRE(cg.inactive_settings() ==
                name_list{"\"Chain driver\": \"offset\" has no effect "
                          "because no branch that forwards it was taken"});
    }

    SECTION("Submodules only forwarded by branches not taken") {
        auto cg = mm.resolve("Branch submod driver");
        REQUIRE(cg.run_as<Value>() == 2);
        REQUIRE(cg.inactive_settings().empty());

        // Binding the default is not a change, so it is not reported
        mm.copy_module("Branch submod driver", "Default");
        mm.change_submod("Default", "b", "Other leaf");
        cg = mm.resolve("Default");
        REQUIRE(cg.run_as<Value>() == 2);
        REQUIRE(cg.inactive_settings().empty());

        mm.copy_module("Branch submod driver", "Changed");
        mm.change_submod("Changed", "b", "Leaf");
        cg = mm.resolve("Changed");
        REQUIRE(cg.run_as<Value>() == 2);
        REQUIRE(cg.inactive_settings() ==
                name_list{"\"Changed\": \"b\" has no effect because no "
                          "branch that forwards it was taken"});
    }
}

TEST_CASE("Drivers: forwarding a submodule") {
    auto mm = make_mm();
    mm.copy_module("Leaf", "Ten");
    mm.change_input("Ten", "x", 10);
    mm.change_submod("Submod driver", "b", "Ten");
    REQUIRE(run(mm, "Submod driver") == 11);
    REQUIRE(run(mm, "Wrapper") == 2);
}

TEST_CASE("Drivers: precedence") {
    auto mm = make_mm();
    mm.change_input("X driver", "x", 5);

    SECTION("A plugin's binding loses to a driver's") {
        // "Chain driver" binds "Adder"'s "b", which the plugin bound
        mm.change_input("Chain driver", "mode", std::string("double"));
        auto cg = mm.resolve("Chain driver");
        REQUIRE(cg.run_as<Value>() == 2);
        REQUIRE(cg.inactive_settings().empty());
    }

    SECTION("The user's value wins over a driver's") {
        mm.change_input("Leaf", "x", 20);
        auto cg = mm.resolve("X driver");
        REQUIRE(cg.run_as<Value>() == 21);
        REQUIRE(cg.input("a/x").source() == Source::user());
        REQUIRE(cg.inactive_settings() ==
                name_list{"\"X driver\": forwarding input \"x\" to \"Leaf\"'s "
                          "input \"x\" has no effect because the user sets "
                          "the same target"});
    }

    SECTION("The user's binding wins over a driver's") {
        mm.change_submod("Adder", "b", "Leaf");
        mm.change_input("Chain driver", "mode", std::string("plain"));
        auto cg = mm.resolve("Chain driver");
        REQUIRE(cg.run_as<Value>() == 2);
        REQUIRE(cg.inactive_settings().size() == 1);
    }

    SECTION("A value set on the call graph wins over a driver's") {
        auto cg = mm.resolve("X driver");
        // The driver's input is free, but so is "Other leaf"'s "x"
        REQUIRE(cg.input("/x").source() == Source::user());
        cg.change_input("a/x", 20);
        REQUIRE(cg.run_as<Value>() == 21);
        REQUIRE(cg.input("a/x").source() == Source::call_graph());
        REQUIRE(cg.inactive_settings().size() == 1);
    }

    SECTION("Settings a driver sets are linked") {
        auto cg = mm.resolve("X driver");
        REQUIRE(cg.settings() == name_list{"/x", "offset", "b/x"});
    }

    SECTION("Values set on the call graph for targets the driver does not") {
        auto cg = mm.resolve("X driver");
        cg.change_input("offset", 3);
        REQUIRE(cg.run_as<Value>() == 9);
        REQUIRE_THROWS_AS(
          cg.unlocked_copy().change_input("offset", std::string("3")),
          std::invalid_argument);
    }

    SECTION("Overriding a required setting throws") {
        mm.change_input("Leaf", "x", 20);
        REQUIRE_THROWS_AS(mm.resolve("Required X driver"), std::runtime_error);
        auto cg = mm.resolve("X driver");
        cg.change_input("a/x", 20);
        REQUIRE(cg.run_as<Value>() == 21);
    }
}

TEST_CASE("Drivers: memoization policy") {
    auto mm = make_mm();
    REQUIRE(run(mm, "Memo driver") == 2);
    REQUIRE(run(mm, "Memo driver") == 2);

    // "Leaf" memoizes, the other modules do not
    REQUIRE(Leaf::calls == 1);
    REQUIRE(OtherLeaf::calls == 2);

    // The ModuleManager's modules are unchanged
    REQUIRE(mm.at("Other leaf").is_memoizable());

    auto cg = mm.resolve("Memo driver");
    REQUIRE_FALSE(cg.memoization("b").value());
    REQUIRE(cg.memoization("b").source() == Source::driver("/"));
    REQUIRE(cg.memoization("a").value());
}

TEST_CASE("Drivers: no memoization holds on to no inputs") {
    auto mm = make_mm();
    mm.add_module<PtrLeaf>("Ptr leaf");
    mm.add_module<PtrDriver>("Ptr driver");
    mm.at("Ptr driver").turn_off_memoization();

    std::weak_ptr<int> weak;
    {
        auto x = std::make_shared<int>(3);
        weak   = x;
        mm.change_input("Ptr driver", "x", SharedInt{x});
        REQUIRE(run(mm, "Ptr driver") == 3);
    }
    mm.erase("Ptr driver");
    REQUIRE(weak.expired());
}

TEST_CASE("Drivers: nested drivers") {
    auto mm = make_mm();
    // The outer driver sets the nested driver's "x", which it forwards
    REQUIRE(run(mm, "Outer driver") == 8);
    // The nested driver in the ModuleManager is unchanged
    REQUIRE(mm.at("X driver").inputs().at("x").value<int>() == 1);
    REQUIRE(run(mm, "X driver") == 2);

    // The nested driver's input is linked, since the outer driver sets it
    auto cg = mm.resolve("Outer driver");
    REQUIRE(cg.settings() == name_list{"/x", "offset", "b/x"});
    REQUIRE(cg.input("root/x").source() == Source::driver("/"));
}

TEST_CASE("Drivers: reaching through nested drivers") {
    auto mm = make_mm();

    SECTION("The enclosing driver's setting wins") {
        // "X driver" would set "Leaf"'s "x" to 1
        auto cg = mm.resolve("Reach-through driver");
        REQUIRE(cg.run_as<Value>() == 8);
        REQUIRE(cg.inactive_settings() ==
                name_list{"\"X driver\": forwarding input \"x\" to \"Leaf\"'s "
                          "input \"x\" has no effect because an enclosing "
                          "driver sets the same target"});
    }

    SECTION("A required setting the enclosing driver overrides throws") {
        REQUIRE_THROWS_AS(run(mm, "Required reach-through driver"),
                          std::runtime_error);
    }

    SECTION("Both drivers' settings of one module apply") {
        // If "Chain driver" did not bind "b" to "Leaf", the sum would be 16;
        // if its "offset" of 0 won, it would be 2
        mm.change_input("Other leaf", "x", 5);
        auto cg = mm.resolve("Outer chain driver");
        REQUIRE(cg.run_as<Value>() == 12);
        REQUIRE(cg.inactive_settings() ==
                name_list{"\"Chain driver\": forwarding input \"offset\" to "
                          "\"Adder\"'s input \"offset\" has no effect because "
                          "an enclosing driver sets the same target"});
    }

    SECTION("A nested driver may remove the outer driver's target") {
        // "Rebind driver" binds "Adder"'s "a" to "Other leaf", so the outer
        // driver's "x" for "Leaf" has no effect
        mm.change_input("Other leaf", "x", 5);
        REQUIRE(run(mm, "Outer rebind driver") == 10);
    }

    SECTION("The memoization policy applies below the nested driver") {
        REQUIRE(run(mm, "Outer memo driver") == 2);
        REQUIRE(run(mm, "Outer memo driver") == 2);
        REQUIRE(Leaf::calls == 1);
        REQUIRE(OtherLeaf::calls == 2);
    }

    SECTION("The ModuleManager's modules are not changed") {
        mm.change_input("Other leaf", "x", 5);
        REQUIRE(run(mm, "Outer chain driver") == 12);
        REQUIRE(run(mm, "Reach-through driver") == 12);
        REQUIRE(mm.at("Leaf").inputs().at("x").value<int>() == 1);
        REQUIRE(mm.at("Adder").inputs().at("offset").value<int>() == 0);
        REQUIRE(&mm.at("Adder").submods().at("b").value() ==
                &mm.at("Other leaf"));
        REQUIRE(run(mm, "Wrapper") == 6);
        REQUIRE(run(mm, "Chain driver") == 6);
        REQUIRE(run(mm, "X driver") == 6);
    }
}

TEST_CASE("Drivers: conditions on any setting") {
    auto mm = make_mm();

    SECTION("A condition tests an input of a nested driver") {
        // "Chain driver" is in "plain" mode, so "Leaf"'s "x" is 20
        auto cg = mm.resolve("Mode test driver");
        REQUIRE(cg.run_as<Value>() == 21);
        REQUIRE(cg.inactive_settings().empty());
    }

    SECTION("The user sets the nested driver's input once") {
        mm.change_input("Chain driver", "mode", std::string("double"));
        REQUIRE(run(mm, "Mode test driver") == 100);
    }

    SECTION("The tested input is one free setting of the call graph") {
        auto cg             = mm.resolve("Mode test driver");
        const auto settings = cg.settings();
        REQUIRE(std::count(settings.begin(), settings.end(), "mode") == 1);
        REQUIRE(cg.input("mode").source().kind() ==
                Source::kind_type::developer);
    }

    SECTION("Changing the tested input switches the branch at once") {
        auto cg = mm.resolve("Mode test driver");
        cg.change_input("mode", std::string("double"));
        REQUIRE(cg.run_as<Value>() == 100);
    }

    SECTION("A condition sees the settings of the enclosing drivers") {
        // "Outer mode driver" sets the mode to "double" before "Mode test
        // driver" tests it
        REQUIRE(run(mm, "Outer mode driver") == 100);
    }

    SECTION("A module without the input: the condition does not hold") {
        mm.change_submod("Mode test driver", "root", "Wrapper");
        auto cg = mm.resolve("Mode test driver");
        REQUIRE(cg.run_as<Value>() == 21);
        REQUIRE(cg.inactive_settings() ==
                name_list{"\"Mode test driver\": the condition \"root/mode\" "
                          "is double does not hold because module "
                          "\"Wrapper\" has no input \"mode\""});
    }

    SECTION("An address which can not be followed") {
        auto cg = mm.resolve("Condition driver 4");
        REQUIRE(cg.run_as<Value>() == 2);
        REQUIRE(cg.inactive_settings() ==
                name_list{"\"Condition driver 4\": the condition "
                          "\"root/root/Not an input\" is 0 does not hold "
                          "because module \"Wrapper\" has no input \"Not an "
                          "input\""});

        cg = mm.resolve("Condition driver 5");
        REQUIRE(cg.inactive_settings() ==
                name_list{"\"Condition driver 5\": the condition "
                          "\"root/root/Not a submodule/x\" is 0 does not "
                          "hold because module \"Wrapper\" has no submodule "
                          "\"Not a submodule\""});
    }

    SECTION("A setting a nested driver sets, in any branch") {
        // Only the second branch of "Chain driver" forwards "offset", and the
        // chain is in "plain" mode
        REQUIRE_THROWS_WITH(
          mm.resolve("Condition driver 0"),
          "\"Condition driver 0\": testing whether "
          "\"root/root/inner/offset\" is 0 failed: \"Chain driver\" sets "
          "input \"offset\" of module \"Adder\" to its input \"offset\" after "
          "the condition is tested, so test \"root/offset\" instead");
    }

    SECTION("A submodule on the way which a nested driver binds") {
        REQUIRE_THROWS_WITH(
          mm.resolve("Condition driver 1"),
          "\"Condition driver 1\": testing whether "
          "\"root/root/inner/b/x\" is 0 failed: \"Chain driver\" binds "
          "submodule \"b\" of module \"Adder\" after the condition is "
          "tested");
    }

    SECTION("A setting the driver sets itself") {
        REQUIRE_THROWS_WITH(
          mm.resolve("Condition driver 2"),
          "\"Condition driver 2\": testing whether "
          "\"root/root/inner/a/x\" is 0 failed: the driver sets input \"x\" "
          "of module \"Leaf\" to its input \"x\" after the condition is "
          "tested, so test \"x\" instead");
    }

    SECTION("An input of a property type") {
        REQUIRE_THROWS_WITH(
          mm.resolve("Condition driver 3"),
          "\"Condition driver 3\": testing whether \"pt/x\" is 0 failed: "
          "\"x\" is an input of a property type, so it is passed on each "
          "call, after the requests are resolved");
    }
}

TEST_CASE("Drivers: a module shared inside and outside a driver") {
    // "Adder" is below "X driver", and also bound directly to "Top"'s "b"
    struct Top : pluginplay::ModuleBase {
        Top() : pluginplay::ModuleBase(this) {
            satisfies_property_type<Value>();
            add_submodule<Value>("a");
            add_submodule<Value>("b");
        }
        result_map_type run_(input_map_type,
                             submodule_map_type submods) const override {
            auto a  = submods.at("a").run_as<Value>();
            auto b  = submods.at("b").run_as<Value>();
            auto rv = results();
            return Value::wrap_results(rv, 100 * a + b);
        }
    };

    auto mm = make_mm();
    mm.change_input("X driver", "x", 5);
    mm.add_module<Top>("Top");
    mm.change_submod("Top", "a", "X driver");
    mm.change_submod("Top", "b", "Adder");

    // Below the driver "Leaf"'s "x" is 5, elsewhere it is 1
    auto cg = mm.resolve("Top");
    REQUIRE(cg.run_as<Value>() == 100 * 6 + 2);

    // The setting is free, since the driver does not set it everywhere, and a
    // user's change applies in both places
    cg = mm.resolve("Top");
    // The view of the setting shows the driver's request too
    REQUIRE(cg.input("/b/a/x").source() == Source::driver("/a"));
    cg.change_input("/b/a/x", 7);
    REQUIRE(cg.run_as<Value>() == 100 * 8 + 8);
}
