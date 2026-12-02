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
#include "../driver/driver_test_modules.hpp"
#include "../test_common.hpp"
#include <pluginplay/call_graph/call_graph_class.hpp>
#include <pluginplay/module_manager/module_manager.hpp>
#include <regex>

using namespace pluginplay;
using testing::OneOut;

namespace {

/// The number of times Leaf::run_ was called
int leaf_runs = 0;

// Returns its input "Threshold", which defaults to 1
DECLARE_MODULE(Leaf);
inline MODULE_CTOR(Leaf) {
    satisfies_property_type<OneOut>();
    add_input<int>("Threshold").set_default(1);
}
inline MODULE_RUN(Leaf) {
    ++leaf_runs;
    auto rv = results();
    return OneOut::wrap_results(rv, inputs.at("Threshold").value<int>());
}

// Returns the sum of its submodules "J builder" and "K builder"
DECLARE_MODULE(Pair);
inline MODULE_CTOR(Pair) {
    satisfies_property_type<OneOut>();
    add_submodule<OneOut>("J builder");
    add_submodule<OneOut>("K builder");
}
inline MODULE_RUN(Pair) {
    auto j  = submods.at("J builder").run_as<OneOut>();
    auto k  = submods.at("K builder").run_as<OneOut>();
    auto rv = results();
    return OneOut::wrap_results(rv, j + k);
}

// Returns its submodule "Fock builder" plus its input "Max iterations"
DECLARE_MODULE(Step);
inline MODULE_CTOR(Step) {
    satisfies_property_type<OneOut>();
    add_submodule<OneOut>("Fock builder");
    add_input<int>("Max iterations").set_default(10);
}
inline MODULE_RUN(Step) {
    auto f  = submods.at("Fock builder").run_as<OneOut>();
    auto rv = results();
    return OneOut::wrap_results(rv,
                                f + inputs.at("Max iterations").value<int>());
}

// Returns the sum of its submodules "Guess" and "Loop"
DECLARE_MODULE(Top);
inline MODULE_CTOR(Top) {
    satisfies_property_type<OneOut>();
    add_submodule<OneOut>("Guess");
    add_submodule<OneOut>("Loop");
}
inline MODULE_RUN(Top) {
    auto g  = submods.at("Guess").run_as<OneOut>();
    auto l  = submods.at("Loop").run_as<OneOut>();
    auto rv = results();
    return OneOut::wrap_results(rv, g + l);
}

// Runs a copy of its submodule "Leaf" with "Threshold" set to 100, as some
// modules do in their run_, and returns that plus the submodule's result
DECLARE_MODULE(Rerunner);
inline MODULE_CTOR(Rerunner) {
    satisfies_property_type<OneOut>();
    add_submodule<OneOut>("Leaf");
}
inline MODULE_RUN(Rerunner) {
    auto& leaf = submods.at("Leaf").value();
    auto copy  = leaf.unlocked_copy();
    copy.change_input("Threshold", 100);
    auto changed = copy.run_as<OneOut>();
    auto rv      = results();
    return OneOut::wrap_results(rv, changed + leaf.run_as<OneOut>());
}

/* The ModuleManager of the tests. Its call graph is:
 *
 *   SCF
 *   ├── Guess ──┐
 *   │           ├── Fock builder ─┬── J builder   (Threshold)
 *   └── Loop ───┘                 └── K builder   (Threshold)
 *
 * Guess and Loop each have the input "Max iterations". With the defaults,
 * running SCF gives 2 * (1 + 1 + 10) = 24.
 */
void add_modules(ModuleManager& mm) {
    mm.add_module<Top>("SCF");
    mm.add_module<Step>("Guess");
    mm.add_module<Step>("Loop");
    mm.add_module<Pair>("Fock");
    mm.add_module<Leaf>("J");
    mm.add_module<Leaf>("K");
}

void wire(ModuleManager& mm) {
    mm.change_submod("SCF", "Guess", "Guess");
    mm.change_submod("SCF", "Loop", "Loop");
    mm.change_submod("Guess", "Fock builder", "Fock");
    mm.change_submod("Loop", "Fock builder", "Fock");
    mm.change_submod("Fock", "J builder", "J");
    mm.change_submod("Fock", "K builder", "K");
}

/// Is any module of @p mm locked?
bool any_locked(const ModuleManager& mm) {
    for(const auto& key : mm.keys())
        if(mm.at(key).locked()) return true;
    return false;
}

using name_list = CallGraph::name_list;

} // namespace

TEST_CASE("Address") {
    SECTION("Default is the root") {
        Address a;
        REQUIRE(a.empty());
        REQUIRE_FALSE(a.anchored());
        REQUIRE(a.to_string().empty());
    }

    SECTION("String form") {
        Address a("J builder/Threshold");
        REQUIRE(a.keys() == Address::key_list{"J builder", "Threshold"});
        REQUIRE_FALSE(a.anchored());
        REQUIRE(a.to_string() == "J builder/Threshold");
    }

    SECTION("A leading / anchors") {
        Address a("/Loop/Max iterations");
        REQUIRE(a.anchored());
        REQUIRE(a.keys() == Address::key_list{"Loop", "Max iterations"});
        REQUIRE(a.to_string() == "/Loop/Max iterations");
        REQUIRE(Address("/").anchored());
        REQUIRE(Address("/").empty());
    }

    SECTION("Sequence form") {
        Address a{"a/b", "c"};
        REQUIRE(a.keys() == Address::key_list{"a/b", "c"});
        REQUIRE(Address({"x"}, true) == Address("/x"));
        REQUIRE(Address("x") != Address("/x"));
    }

    SECTION("Empty keys") {
        REQUIRE_THROWS_AS(Address("a//b"), std::invalid_argument);
        REQUIRE_THROWS_AS(Address("a/"), std::invalid_argument);
    }
}

TEST_CASE("CallGraph") {
    ModuleManager mm;
    add_modules(mm);

    SECTION("Resolving checks readiness") {
        // SCF's submodules are not set
        REQUIRE_THROWS_AS(mm.resolve("SCF"), std::runtime_error);
    }

    wire(mm);

    SECTION("Resolving") {
        auto cg = mm.resolve("SCF");

        // The shared Fock builder is one node
        REQUIRE(cg.nodes() == name_list{"/", "Guess", "Fock builder",
                                        "J builder", "K builder", "Loop"});

        // Named by their shortest unique addresses
        REQUIRE(cg.settings() ==
                name_list{"Guess/Max iterations", "J builder/Threshold",
                          "K builder/Threshold", "Loop/Max iterations"});

        auto threshold = cg.input("J builder/Threshold");
        REQUIRE(threshold.source() == Source::developer());
        REQUIRE(threshold.value().value<int>() == 1);
        REQUIRE_FALSE(cg.locked());
    }

    SECTION("The settings of the modules are copied with their sources") {
        mm.change_input("J", "Threshold", 5);
        auto cg        = mm.resolve("SCF");
        auto threshold = cg.input("J builder/Threshold");
        REQUIRE(threshold.source() == Source::user());
        REQUIRE(threshold.value().value<int>() == 5);

        // Later changes to the modules do not change the CallGraph
        mm.change_input("J", "Threshold", 6);
        REQUIRE(cg.input("J builder/Threshold").value().value<int>() == 5);
    }

    SECTION("Cycles") {
        mm.change_submod("Fock", "J builder", "Guess");
        REQUIRE_THROWS_AS(mm.resolve("SCF"), std::runtime_error);
        REQUIRE_THROWS_AS(mm.run_as<OneOut>("SCF"), std::runtime_error);
    }

    SECTION("Drivers are not supported yet") {
        mm.add_module<testing::drivers::XDriver>("Driver");
        REQUIRE_THROWS_AS(mm.resolve("Driver"), std::runtime_error);
    }

    SECTION("Addressing") {
        auto cg = mm.resolve("SCF");

        SECTION("Suffixes") {
            REQUIRE(cg.input("Fock builder/J builder/Threshold").source() ==
                    Source::developer());
            REQUIRE(
              cg.input("Guess/Fock builder/J builder/Threshold").has_value());
        }

        SECTION("Keys are case-insensitive") {
            REQUIRE(cg.input("j BUILDER/threshold").has_value());
        }

        SECTION("Anchored") {
            REQUIRE(cg.input("/Loop/Max iterations").has_value());
            REQUIRE_THROWS_AS(cg.input("/Max iterations"), std::out_of_range);
        }

        SECTION("No match") {
            REQUIRE_THROWS_AS(cg.input("Not a setting"), std::out_of_range);
            REQUIRE_THROWS_AS(cg.input("Loop/Threshold"), std::out_of_range);
        }

        SECTION("Ambiguous") {
            REQUIRE_THROWS_WITH(
              cg.input("Threshold"),
              "The input \"Threshold\" is ambiguous. It matches \"J "
              "builder/Threshold\", \"K builder/Threshold\".");
            REQUIRE_THROWS_AS(cg.input("Threshold"), std::invalid_argument);
        }

        SECTION("Inputs of property types are not settings") {
            // Make one of Leaf's inputs a property type input
            mm.at("K").add_property_type<testing::OneIn>();
            REQUIRE_THROWS_AS(mm.resolve("SCF").input("Option 1"),
                              std::out_of_range);
        }

        SECTION("Submodules") {
            auto bound = cg.submod("Guess/Fock builder");
            REQUIRE(bound.source() == Source::user());
            REQUIRE(&bound.value() == &mm.at("Fock"));
            REQUIRE_THROWS_AS(cg.submod("Fock builder"), std::invalid_argument);
        }

        SECTION("Nodes") {
            REQUIRE(cg.memoization().value());
            REQUIRE(cg.memoization("/").value());
            REQUIRE(cg.memoization("Fock builder").value());
            REQUIRE_THROWS_AS(cg.memoization("Not a node"), std::out_of_range);
        }
    }

    SECTION("change_input") {
        auto cg = mm.resolve("SCF");
        cg.change_input("J builder/Threshold", 5);

        auto threshold = cg.input("J builder/Threshold");
        REQUIRE(threshold.value().value<int>() == 5);
        REQUIRE(threshold.source() == Source::call_graph());
        REQUIRE(threshold.records().size() == 2);

        // Not the ModuleManager's module
        REQUIRE(mm.at("J").inputs().at("Threshold").value<int>() == 1);

        SECTION("Shared nodes are changed everywhere") {
            cg.change_input("/Guess/Fock builder/J builder/Threshold", 7);
            REQUIRE(cg.input("/Loop/Fock builder/J builder/Threshold")
                      .value()
                      .value<int>() == 7);
        }

        SECTION("Errors are found at once") {
            REQUIRE_THROWS_AS(cg.change_input("Threshold", 2),
                              std::invalid_argument);
            REQUIRE_THROWS_AS(cg.change_input("Treshold", 2),
                              std::out_of_range);
            REQUIRE_THROWS_AS(
              cg.change_input("J builder/Threshold", std::string("2")),
              std::invalid_argument);
        }
    }

    SECTION("Memoization flags") {
        auto cg = mm.resolve("SCF");
        cg.turn_off_memoization("Fock builder");
        REQUIRE_FALSE(cg.memoization("Fock builder").value());
        REQUIRE(cg.memoization("Fock builder").source() ==
                Source::call_graph());
        REQUIRE(mm.at("Fock").is_memoizable());

        cg.turn_on_memoization("Fock builder");
        REQUIRE(cg.memoization("Fock builder").value());
    }

    SECTION("split") {
        auto cg = mm.resolve("SCF");
        cg.split("/Guess/Fock builder");
        REQUIRE(cg.nodes().size() == 7);

        // Fock builder is two nodes now, but J builder is still shared
        REQUIRE_THROWS_AS(cg.memoization("Fock builder"),
                          std::invalid_argument);
        cg.change_input("/Guess/Fock builder/J builder/Threshold", 3);
        REQUIRE(cg.input("/Loop/Fock builder/J builder/Threshold")
                  .value()
                  .value<int>() == 3);

        // A node with one place is not copied
        cg.split("/Guess/Fock builder");
        REQUIRE(cg.nodes().size() == 7);

        // Splitting J builder too gives Guess its own
        cg.split("/Guess/Fock builder/J builder");
        REQUIRE(cg.nodes().size() == 8);
        cg.change_input("/Guess/Fock builder/J builder/Threshold", 4);
        REQUIRE(cg.input("/Loop/Fock builder/J builder/Threshold")
                  .value()
                  .value<int>() == 3);
        REQUIRE(cg.run_as<OneOut>() == (4 + 1 + 10) + (3 + 1 + 10));
    }

    SECTION("Running") {
        auto cg = mm.resolve("SCF");
        REQUIRE(cg.run_as<OneOut>() == 24);
        REQUIRE(cg.locked());
        REQUIRE(cg.root_module().locked());
        REQUIRE(&cg.root_module() != &mm.at("SCF"));
        REQUIRE_FALSE(any_locked(mm));
        REQUIRE(cg.run().at("Result 1").value<int>() == 24);

        SECTION("Locked CallGraphs can not be changed") {
            REQUIRE_THROWS_AS(cg.change_input("J builder/Threshold", 2),
                              std::runtime_error);
            REQUIRE_THROWS_AS(cg.turn_off_memoization(), std::runtime_error);
            REQUIRE_THROWS_AS(cg.split("/Guess/Fock builder"),
                              std::runtime_error);
        }

        SECTION("unlocked_copy") {
            auto copy = cg.unlocked_copy();
            REQUIRE_FALSE(copy.locked());
            copy.change_input("J builder/Threshold", 5);
            REQUIRE(copy.run_as<OneOut>() == 32);
            REQUIRE(cg.input("J builder/Threshold").value().value<int>() == 1);
        }

        SECTION("Changed settings") {
            auto other = mm.resolve("SCF");
            other.change_input("Loop/Max iterations", 20);
            REQUIRE(other.run_as<OneOut>() == 34);
        }

        SECTION("profile_info") {
            // One line per run, then the submodules
            std::regex corr("^(\\d\\d-\\d\\d-\\d{4} [^\\n]* ms\\n)+  Guess\\n");
            REQUIRE(std::regex_search(cg.profile_info(), corr));
            REQUIRE(mm.resolve("SCF").profile_info().empty());
        }
    }

    SECTION("Running through the ModuleManager") {
        REQUIRE(mm.run_as<OneOut>("SCF") == 24);
        REQUIRE_FALSE(any_locked(mm));

        // So the modules can still be changed
        mm.change_input("J", "Threshold", 2);
        REQUIRE(mm.run_as<OneOut>("SCF") == 26);
        REQUIRE(mm.at("SCF").run_as<OneOut>() == 26);
        REQUIRE_FALSE(any_locked(mm));

        // The module reports the timing of its last run
        std::regex corr("^(\\d\\d-\\d\\d-\\d{4} [^\\n]* ms\\n)+  Guess\\n");
        REQUIRE(std::regex_search(mm.at("SCF").profile_info(), corr));
    }

    SECTION("Results are memoized across CallGraphs") {
        leaf_runs = 0;
        REQUIRE(mm.resolve("SCF").run_as<OneOut>() == 24);
        // J and K run once each, since Fock builder is shared
        REQUIRE(leaf_runs == 2);

        REQUIRE(mm.resolve("SCF").run_as<OneOut>() == 24);
        REQUIRE(mm.run_as<OneOut>("SCF") == 24);
        REQUIRE(leaf_runs == 2);

        // Only J's state changed, so only J runs again
        auto cg = mm.resolve("SCF");
        cg.change_input("J builder/Threshold", 5);
        REQUIRE(cg.run_as<OneOut>() == 32);
        REQUIRE(leaf_runs == 3);

        // Unless memoization is off. Fock builder is not memoized either then,
        // so Guess and Loop each run it, and K runs twice.
        auto off = mm.resolve("SCF");
        off.turn_off_memoization("K builder");
        REQUIRE(off.run_as<OneOut>() == 24);
        REQUIRE(leaf_runs == 5);
    }

    SECTION("Modules may run changed copies of their submodules") {
        mm.add_module<Rerunner>("Rerunner");
        mm.change_submod("Rerunner", "Leaf", "J");
        // The submodule given to run_ is locked, so the result is 100 + 1
        REQUIRE(mm.run_as<OneOut>("Rerunner") == 101);
        REQUIRE_FALSE(any_locked(mm));
    }
}
