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
"""Draws concepts_diagram.png, which is used by concepts.rst.

The PNG is generated, so change this script and rerun it rather than editing
the PNG:

    python3 -m pip install pillow
    python3 draw_concepts_diagram.py

The script prints a warning if a label or an arrow collides with something
else. See ``diagram_tools.py`` for the symbols and colors, and for how the PNG
is made.
"""

from diagram_tools import STAGES, Diagram, main


def concepts_diagram(fonts):
    """The concepts and how they relate; see concepts.rst."""
    d = Diagram(1818, 1212, fonts)
    for name, stage, column, row in [
        ("Plugin", "distribution", 0, 0),
        ("Module manager", "import", 2, 1),
        ("Variant", "import", 4, 1),
        ("Module graph", "configuration", 1, 2),
        ("Module", "configuration", 2, 2),
        ("Driver", "distribution", 3, 2),
        ("Overlay", "configuration", 4, 2),
        ("Module\nimplementation", "distribution", 0, 3),
        ("Constant module", "execution", 1, 3),
        ("Binding", "any", 2, 3),
        ("Property type", "distribution", 0, 4),
        ("Variable", "any", 1, 4),
        ("Path", "any", 2, 4),
    ]:
        d.card(name, stage, 169 + 370 * column, 126 + 240 * row)

    def relate(tail, text, tip, bow, below=0):
        d.arrow(d.side(*tail), d.side(*tip), text, bow, below)

    plugin, manager, variant = "Plugin", "Module manager", "Variant"
    graph, module, driver = "Module graph", "Module", "Driver"
    overlay, implementation = "Overlay", "Module implementation"
    constant, binding, variable = "Constant module", "Binding", "Variable"
    property_type, path = "Property type", "Path"

    relate((plugin, "bottom"), "carries", (implementation, "top"), 8)
    relate((plugin, "right", -22), "carries", (variant, "left", -34), -14)
    relate((manager, "left", -20), "imports", (plugin, "right", 34), 10)
    relate((manager, "right"), "names", (variant, "left", 4), -5)
    relate((manager, "bottom"), "names", (module, "top"), 5)
    relate((manager, "bottom", -62), "resolves", (graph, "top", 50), -8)
    relate((variant, "bottom"), "has an", (overlay, "top"), -5)
    relate((variant, "left", 38), "overlays a base", (module, "right", -34), 8)
    relate((graph, "right"), "has nodes", (module, "left"), -4)
    relate((driver, "left"), "is a", (module, "right", 4), 4)
    relate((driver, "right"), "makes", (overlay, "left"), -4)
    relate((module, "left", 36), "has an", (implementation, "right", -30), -8)
    relate((constant, "top", 50), "is a, replaces", (module, "bottom", -62), 8)
    relate((module, "bottom"), "holds\nconfiguration", (binding, "top"), -5)
    relate((overlay, "left", 36), "changes", (binding, "right", -24), -8)
    relate((overlay, "bottom", -50), "rules use", (path, "right", -20), -16)
    relate(
        (implementation, "bottom", -20),
        "satisfies",
        (property_type, "top", -20),
        4,
    )
    relate(
        (implementation, "bottom", 62),
        "declares parameters,\nsubmodules",
        (variable, "top", -50),
        -6,
    )
    relate(
        (property_type, "right"),
        "declares\ninputs, results",
        (variable, "left"),
        -4,
        below=42,
    )
    relate(
        (binding, "bottom", -62), "gives a value to", (variable, "top", 50), 6
    )
    relate((path, "left"), "names", (variable, "right"), 4)
    d.legend(1220, 64, list(STAGES))
    return d


if __name__ == "__main__":
    main("concepts_diagram", concepts_diagram)
