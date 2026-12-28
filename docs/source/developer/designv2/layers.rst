.. Copyright 2026 NWChemEx-Project
..
.. Licensed under the Apache License, Version 2.0 (the "License");
.. you may not use this file except in compliance with the License.
.. You may obtain a copy of the License at
..
.. http://www.apache.org/licenses/LICENSE-2.0
..
.. Unless required by applicable law or agreed to in writing, software
.. distributed under the License is distributed on an "AS IS" BASIS,
.. WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
.. See the License for the specific language governing permissions and
.. limitations under the License.

.. _designv2_layers:

######
Layers
######

The classes of the second design are partitioned into five *layers*. Each
layer is a part of PluginPlay's source code with one responsibility, and the
layers are ordered: the code of a layer may use the layers below it, but never
the layers above it. The class pages (see :ref:`designv2_classes`) are grouped
by layer.

*****************
Statement of Need
*****************

The second design has many small classes, each designed on its own page.
Without a partition, nothing stops any class from using any other, and
dependencies grow in both directions. In the first design, for example, the
headers in ``module/`` and in ``call_graph/`` include one another, so neither
can be understood, tested, or changed without the other. Layers give each
class a place, say which classes it may use, and say what a reader can ignore
when working on one part of PluginPlay.

**************
Considerations
**************

The considerations are numbered so that discussions can refer to them.
Layers are new, so all of them are marked *(new)*.

LA1. One-way dependencies *(new)*
   For any two layers, either one depends on the other, or neither depends on
   the other. A layer never depends on a layer above it, even indirectly.

LA2. A reason other than dependencies *(new)*
   Each layer has a responsibility, which says why its classes belong
   together. "The classes of B need the classes of A" is a consequence of the
   partition, not the reason for the partition.

LA3. Every class in one layer *(new)*
   Each class, including the ones not designed yet, belongs to exactly one
   layer, and its page is with the pages of that layer.

LA4. Code partitioning only *(new)*
   Layers organize the source code. They are not separately versioned or
   installed, and they do not promise a stable ABI.

Not required
============

- **ABI boundaries.** A layer could be built as its own library, so that a
  change to an upper layer does not require rebuilding code which only uses
  the lower ones. This is not a goal for now (LA4), but the partition does not
  prevent it (see `Further Considerations`_).
- **Layers within a layer.** A layer may have classes which depend on one
  another, *e.g.*, ``BindingMap`` on ``Binding``. Ordering the classes within
  a layer is left to the class pages.

******
Design
******

From the bottom up, the layers are:

.. list-table::
   :header-rows: 1
   :widths: 15 35 50

   * - Layer
     - Responsibility
     - Classes
   * - Values
     - Holding values of any type, from C++ or Python
     - ``TypeInfo``, ``AnyValue``
   * - Property types
     - The interface between a caller and a module
     - ``Variable``, ``Field``, ``Binding``, ``BindingMap``,
       ``PropertyTypeInfo``, ``PropertyType``
   * - Modules
     - Running a module whose configuration is fixed
     - ``Parameter``, ``Submodule``, module implementation, ``Module``,
       constant module, the calls of the run trace
   * - Configuration
     - Changing configuration bindings
     - ``Path``, overlay, driver implementation, variant, plugin
   * - Session
     - The user's registry of modules, and the calculations made from it
     - module manager, module graph

Classes not designed yet are named by their concept (see
:ref:`designv2_concepts`).

Values
======

The values layer knows nothing about modules. It erases the type of a value,
and converts values between C++ and Python. ``TypeInfo`` and ``AnyValue``
would be the same if PluginPlay had no modules at all.

Property Types
==============

The property types layer describes how a module is called: the variables
which are common to every kind (``Variable``), the fields a property type
declares (``Field``), how a variable is bound (``Binding`` and
``BindingMap``), and the property types themselves (``PropertyTypeInfo`` and
``PropertyType``). No module has to exist to declare or inspect a property type,
nor is a module required to wrap, or unwrap, fields with a property type.

``Variable``, ``Binding``, and ``BindingMap`` are also used by the layers
above, for parameters and submodules. They are in this layer because fields
need them, and they are written for any kind of variable. A kind of variable
from an upper layer extends them from its own layer, *e.g.*, the
specialization ``detail_::BoundValue<Module>`` (see B13 of
:ref:`designv2_binding`) is in the modules layer, with ``Module``.

Modules
=======

The modules layer runs a module, given its configuration bindings. It holds
what a developer declares in a module's constructor, *i.e.*, the parameters
(``Parameter``) and submodules (``Submodule``), the module implementation, the
module itself, and constant modules. Everything in it is an immutable value.
It has no names of modules in a registry, no paths, and no overlays: a
default submodule binding is the key of a module, kept as a string, and a
module offers the layer above only primitives which make a new module with
one binding changed.

When a module calls a submodule, the call is recorded in the run trace (see
:ref:`designv2_run_trace`). The records of the calls are therefore in this
layer. What only the module graph knows, *e.g.*, which overlay rules were
inactive, is added by the session layer.

Configuration
=============

The configuration layer changes configuration bindings, which only overlays
do (see :ref:`designv2_invariants`). It holds the classes which name
variables (``Path``) and which make overlays: drivers, whose ``configure``
returns an overlay, variants, which are a base module's name and an overlay,
and plugins, which carry implementations and variants.

A driver implementation is a module implementation, and rewires its
submodules at run time with the primitives of the modules layer, but it
belongs here because it makes overlays. ``Path`` needs nothing from the layers
below, and is here because only configuration names variables by path.

Session
=======

The session layer holds the user's state: the module manager, which names
modules and variants, imports plugins, and resolves modules, and the module
graphs it resolves. Only this layer knows which modules are registered, and
it is where driver ``configure`` functions are called, during resolution.
Nothing below it looks up a module by name, and drivers inspect modules, not
module graphs (see :ref:`designv2_driver`).

Code
====

Each layer is a directory of PluginPlay's source code, for the headers and
for the sources, *e.g.*, ``values/``, ``property_types/``, ``modules/``,
``configuration/``, and ``session/``. A file may include files of its own
layer and of the layers below it (LA1). The class pages are partitioned the
same way.

Python
======

The Python interface follows the same layers. A class's Python bindings are
in the same layer as the class, so exporting a layer needs only the layers
below it.

**********************
Further Considerations
**********************

- **Checking the dependencies.** Nothing checks LA1 automatically yet. A test
  which looks for an include of an upper layer, or a CMake target per layer
  which links only the layers below it, would make a violation a build or CI
  failure.
- **Libraries per layer.** If a CMake target is made per layer, a repository
  which only declares property types could link only the values and property
  types layers, and would not need to be rebuilt when the layers above
  change. This is not a goal now (LA4).
- **The run trace.** Its records of calls are in the modules layer, and what
  the module graph adds is in the session layer. Whether this is one class or
  two is decided on the run trace's page.
