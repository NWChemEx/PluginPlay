# Copyright 2026 NWChemEx-Project
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
# http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
"""Draws actor_diagram.png, which is used by operations.rst.

The PNG is generated, so change this script and rerun it rather than editing
the PNG:

    python3 -m pip install pillow
    python3 draw_actor_diagram.py

The script prints a warning if a label or an arrow collides with something
else. See ``diagram_tools.py`` for the symbols and colors, and for how the PNG
is made.
"""

from diagram_tools import STAGES, Diagram, main


def actor_diagram(fonts):
    """The actors and the operations they perform; see operations.rst."""
    d = Diagram(1808, 1334, fonts)
    columns = [179 + 290 * i for i in range(6)]
    d.actor("Developer", 64, 64, 1100)
    d.actor("User", 64, 540, 1680)
    d.actor("Framework", 64, 1150, 810)
    d.actor("Driver", 934, 1150, 810)
    top_row = [
        ("Property type", "distribution"),
        ("Module\nimplementation", "distribution"),
        ("Driver\nimplementation", "distribution"),
        ("Plugin", "distribution"),
    ]
    bottom_row = [
        ("Variant", "import"),
        ("Module manager", "import"),
        ("Module graph", "configuration"),
        ("Module", "configuration"),
        ("Overlay", "configuration"),
        ("Constant module", "execution"),
    ]
    for y, row in [(386, top_row), (892, bottom_row)]:
        for x, (name, stage) in zip(columns, row):
            d.card(name, stage, x, y, width=230)

    def act(y, side, operations):
        for name, text, bow in operations:
            tip = d.side(name, side)
            d.arrow((tip[0], y), tip, text, bow)

    overlay = "Apply an Overlay,\nWrap a Submodule"
    result = "Bind a Result\nas a Module"
    developer = [
        ("Property type", "Declare a\nProperty Type", 5),
        ("Module implementation", "Define a Module\nImplementation", -5),
        ("Driver implementation", "Define a Driver\nImplementation", 5),
        ("Plugin", "Define a\nPlugin", -5),
    ]
    user = [
        ("Variant", "Register a\nVariant", 5),
        (
            "Module manager",
            "Import a Plugin,\nRegister an\nImplementation",
            -5,
        ),
        ("Module graph", "Resolve, Inspect,\nChange a Binding,\nRun", 5),
        ("Overlay", overlay, -5),
        ("Constant module", result, 5),
    ]
    framework = [
        ("Module manager", "Register, when a\nplugin is imported", 5),
        ("Module graph", "Resolve, when the\nuser runs a module", -5),
    ]
    driver = [
        (
            "Module",
            "Configure, Inspect,\nRewire at Run Time,\n"
            "Share an Intermediate,\nThread State, Dispatch",
            5,
        ),
        ("Overlay", overlay, -5),
        ("Constant module", result, 5),
    ]
    act(192, "top", developer)
    act(668, "top", user)
    act(1141, "bottom", framework)
    act(1141, "bottom", driver)
    d.legend(1220, 64, [stage for stage in STAGES if stage != "any"])
    return d


if __name__ == "__main__":
    main("actor_diagram", actor_diagram)
