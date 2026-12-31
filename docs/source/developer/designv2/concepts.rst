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

.. _designv2_concepts:

############
Key Concepts
############

This page defines the pieces of the second design of PluginPlay, so that the
other pages can use them with one meaning. For each piece it says what the
piece is, what it is responsible for, what it is not, and how it relates to
the other pieces. It does not design an API; the component pages do.

.. figure:: images/concepts_diagram.png
   :align: center
   :alt: Each concept as a box, with arrows labeled by how the concepts
         relate, e.g., a driver is a module and a module graph has modules as
         its nodes.

   The concepts and how they relate. An arrow reads from its tail to its
   head, *e.g.*, "Driver is a Module". A box's color is the stage at which
   the piece is made.

.. _designv2_variables_and_bindings:

**********************
Variables and Bindings
**********************

The design distinguishes a *variable*, *i.e.*, a named place that can hold a
value, from a *binding*, *i.e.*, a variable together with the value it
holds. There are four kinds of variables:

- An **input** is a value a caller must provide to a module.
- A **result** is a value a module returns to its caller.
- A **parameter** is a value a module depends on that is not part of its
  property type. The first design called parameters "module-specific
  inputs".
- A **submodule** is a place in the body of a module where it calls another
  module. It is declared by the property type the module it calls must
  satisfy.

Inputs and results are declared by property types, and are together called
**fields**. Parameters and submodules are declared by module
implementations.

A binding is named after its variable, *e.g.*, a submodule and the module
bound to it are a "submodule binding". The four kinds of bindings fall into
two groups:

.. list-table::
   :header-rows: 1
   :widths: 20 20 30 30

   * - Binding
     - Group
     - Made by
     - When
   * - Input binding
     - Call
     - The caller
     - When the module is called
   * - Result binding
     - Call
     - The module
     - When the module returns
   * - Parameter binding
     - Configuration
     - The developer, as a default; then plugins, the user, and drivers
     - A default may be made at distribution, when the implementation is
       defined; it may be changed until the module runs
   * - Submodule binding
     - Configuration
     - The developer, as a default; then plugins, the user, and drivers
     - As for parameter bindings; a driver may also change it while it runs

**Call bindings** exist for one call, and only the caller and the module make
them. **Configuration bindings** are what a module holds, and what overlays
change. A parameter or a submodule may be unbound, which makes the module not
ready to run.

Configuration bindings come from several users and the order of importance is
fixed. The order is:

#. the developer, in the module's constructor;
#. a plugin or the user, through the overlays of variants;
#. a driver, when it configures or rewires its subtree; and
#. the user, on a module graph.

The order is the order in which overlays are applied, so no binding needs to
record who made it. The user configures module graphs, not the modules of the
module manager, so a variant the user registers is a reusable configuration,
which a driver may change; to override a driver, the user configures the
module graph.

Note that in the event of nested drivers, outer drivers have more precedence
than inner drivers. Outer drivers are closer to the user, and therefore convey
the user's intent more directly. Since a user's binding always
beats a driver's, the user can override this and set inner drivers manually.

********
Overview
********

.. list-table::
   :header-rows: 1
   :widths: 20 40 20 20

   * - Piece
     - Holds
     - Made by
     - When
   * - Property type
     - The interface for calling a module, *i.e.*, its fields
     - A developer
     - At distribution
   * - Module implementation
     - The code of a module, the property type it satisfies, its parameters
       and submodules, and their default bindings
     - A developer
     - At distribution
   * - Module
     - An implementation and its configuration bindings
     - A plugin, the user, or a driver
     - Whenever a configuration binding changes
   * - Driver
     - A module whose implementation may change the configuration bindings
       of its subtree
     - A developer
     - At distribution
   * - Overlay
     - Ordered rules that change configuration bindings
     - A plugin, the user, or a driver
     - Whenever configuration changes
   * - Variant
     - A base module's name and an overlay
     - A plugin or the user
     - At distribution, for a plugin; when it is registered, for the user
   * - Plugin
     - Implementations and variants
     - A developer
     - At distribution
   * - Module manager
     - A name for each module and variant
     - The user
     - At start up
   * - Path
     - The names of the submodules that lead to a variable, possibly with
       wildcards
     - A user, a plugin, or a driver
     - Whenever a variable is named
   * - Module graph
     - A fully configured, ready module, and the user's view of its
       configuration bindings
     - Resolving a module
     - Before a calculation runs
   * - Constant module
     - Result bindings for chosen input bindings, in front of the module
       they replace
     - A driver or the user
     - Whenever a result is to be reused

.. _designv2_property_type:

*************
Property Type
*************

A property type is an interface: the inputs a caller must bind and the
results a module promises to bind. A caller runs a module *as* a property
type. In PluginPlay v2, a module satisfies exactly one property type, so a
caller always provides every input the module needs (see P7 of
:ref:`designv2_statement_of_need`).

- **Responsible for:** the types, names, and order of the fields of the
  interface.
- **Is not:** an implementation, or a place for parameters. A value that only
  some implementations need is a parameter of those implementations, not an
  input of the property type. Nor is it substitutable for the property types
  it is derived from: a property type may be derived from another, as a
  convenient way to declare its fields, but a module is only ever run as the
  property type it satisfies, never as a base of it. See
  :ref:`designv2_upcasting_property_types` for a proposed design that
  enables upcasting property types.
- **Relations:** submodules are declared by property type, so any module that
  satisfies it may be bound. To use a module where another property type is
  expected, it is wrapped by an adapter which satisfies that property type.

A value that a module needs, but which only some callers have, is obtained
through a submodule, not by deriving a property type with an extra input (unless
the scenario occurs often enough that it makes sense to introduce a new property
type).

An input may itself be a module. For this to happen, the corresponding property
type must be defined to take a module as an input. In turn, the property type
must represent something that **always** needs a module as an input. A familiar
example would be the property type for an optimizer which will need a function
to optimize. If the module dictates how an intermediate is calculated, the the
developer should prefer to use a submodule instead of taking the module as an
input. When an input is a module, the input's type names the property type the
module must satisfy.

.. _designv2_module_implementation:

*********************
Module Implementation
*********************

A module implementation is the developer's code: the function that computes
the result bindings from the input bindings, plus what the developer declared
in the module's constructor, *i.e.*, the property type it satisfies, its
parameters and submodules and, optionally, their default bindings, its
description, and its citations. A default submodule binding names a module by
its key in the module manager, which may be a module of another plugin. The
key is looked up when a module graph is resolved, so it does not matter in
which order plugins are imported.

- **Responsible for:** computing results from inputs, parameters, and
  submodules, on the runtime it is given when it is run.
- **Is not:** changed after it is constructed. Every module made from an
  implementation shares it.
- **Relations:** a module is an implementation plus configuration bindings.

.. _designv2_module:

******
Module
******

A module is an *immutable value*. It consists of:

- an implementation;
- its **parameter bindings**; and
- its **submodule bindings**, *i.e.*, for each submodule, the module bound to
  it.

The parameter and submodule bindings are the module's configuration. A change
to a module, made by a user, a plugin, or a driver, is an overlay (see
`Overlay`_). Applying the overlay does not modify the module. It returns a new
module, which shares every part the overlay did not touch with the old one
(see the `copy-on-write idiom`_). An overlay is not always applied when it is
made, *e.g.*, a plugin's overlays are applied when its variants are looked up
(see `Variant`_). Because no module is ever modified, no module needs to be
locked.

A module may also hold the runtime it runs on. Since modules are immutable,
giving a module another runtime creates a new module. N.b., the new module is
not an overlay, because the runtime is not part of the configuration (it
instead says where the module runs). When a module calls a submodule, by
default, the submodule runs on the caller's runtime; however, the caller may
instead give the submodule a different runtime, *e.g.*, a part of its own.

- **Responsible for:** being a complete, self-describing configuration of a
  computation. Two modules with the same implementation and the same
  configuration bindings are equal, even if their runtimes differ. Comparing
  runtimes would not make equal modules give equal results anyway, since a
  caller can give a module another runtime just before it calls it.
- **Is not:** necessarily ready. A module with an unbound parameter or
  submodule is a valid value which can not be run yet.
- **Relations:** a module and the modules bound below it form a directed
  acyclic graph. A module bound in several places is the same value in each.

.. _designv2_driver:

******
Driver
******

A driver is a module whose implementation may change the configuration
bindings of the modules below it. A plain module runs the submodules it is
given, as they are given. A driver may also:

- **configure** its subtree from its parameter bindings. Before the
  calculation runs, the driver is given its parameter bindings, and those of
  the modules below it, and returns an overlay. This is a pure function of
  those bindings, so its result can be shown to the user before anything
  runs.
- **rewire** its submodules while it runs, from data, *e.g.*, by binding a
  constant module made from a result. A rewired submodule is a new module,
  used only by this call. The rest of the calculation, including other users
  of the same submodule, is unchanged.

In summary:

- **Responsible for:** configuration that depends on parameters or on data,
  so that the user binds one parameter rather than many.
- **Is not:** able to bind, at run time, a module that is not already one of
  its own submodules or a constant module. Every module that can run is
  therefore part of the module graph before the run.
- **Relations:** drivers nest. When an outer driver and an inner driver bind
  the same variable, the outer driver wins.

Before it makes an overlay, a driver inspects the bindings it will change. If a
change it needs has no target, it throws. If an optional change has no
target, it leaves the change out. A user's binding always beats a driver's,
so a driver whose results would be wrong if the user overrode one of its
bindings checks for that when it runs, and throws.

.. _designv2_overlay:

*******
Overlay
*******

An overlay is an ordered list of rules. Each rule is a **path**, which names
the variables it binds (see `Path`_), and a **value**, which they are bound
to:

- for a parameter, a value of the parameter's type;
- for a submodule, a module, or a *wrap* of a module: the wrapping module is
  bound in place of the module bound to the submodule, and that module is
  bound to a named submodule of the wrapping module; or
- for either, a reset, which gives the variable back the developer's
  default (or leaves it unbound, if there is none).

A rule whose path matches nothing does nothing, and is reported as
*inactive*. A driver which needs a rule to take effect checks, before it makes
the overlay, that the rule's target exists (see `Driver`_).

- **Responsible for:** every change of a configuration binding. The user,
  plugins, and drivers all change configuration bindings by applying overlays,
  and by no other means.
- **Is not:** able to make call bindings, which only callers and modules
  make. It is also not applied to what it inserts: a rule's path matches the
  modules as they were before the overlay.

.. _designv2_variant:

*******
Variant
*******

A variant is an entry of the module manager defined as the name of a
base module plus an overlay. Looking it up gives an ordinary module: the base
module's *current* value with the overlay applied. Later changes to the base
module therefore reach the variant, unless the overlay also changes the
same configuration (the overlay's change wins).

Storing the result of applying the overlay would be a new module: since
modules are immutable, later changes to the base module would not reach it,
and which bindings it has would depend on the order in which the base module
was changed and the new module was taken.

- **Responsible for:** naming a configuration of a module, which follows the
  base module.
- **Is not:** a different kind of module, nor a copy. Once looked up it is a
  module like any other. Registering a module again under a new key, and then
  changing the copy, is replaced by a variant.
- **Relations:** the base may itself be a variant.

.. _designv2_plugin:

******
Plugin
******

A plugin is a distribution vessel. It carries:

- module implementations, whose default bindings are declared by their
  developers; and
- variants, *i.e.*, modules whose configuration bindings differ from
  those defaults.

Its contents are fixed when it is distributed. Importing it registers them in
a module manager.

In summary:

- **Responsible for:** what a user gets by importing it.
- **Is not:** involved in a calculation. Once imported, its contents belong to
  the module manager.


.. _designv2_module_manager:

**************
Module Manager
**************

The module manager is the user's registry. It maps names to modules and
variants, imports plugins, and resolves module graphs.

- **Responsible for:** the modules a user can choose from, and the variants
  made from them.
- **Is not:** changed by resolving or running anything.

.. _designv2_path:

****
Path
****

A **path** names a variable, *i.e.*, a parameter or a submodule, in a graph
of modules by the names of the submodules that lead to it, followed by the
variable's name, *e.g.*, ``"SCF/Fock builder/Threshold"``.

- A path that starts with ``/`` starts at the root. A path that starts with
  ``./`` starts at the "current module" (meaning of "current" should be clear
  from context, *e.g.*, when specifying a driver's submodule the current module
  would be the driver). Any other path may be a suffix of a full
  path. ``"/"`` alone selects the root module, ``"."`` alone selects the
  "current" module, and the empty path ``""`` names no path.
- A path may contain the wildcard ``**``, which matches any number of
  submodule names, *e.g.*, ``"**/Four-center ERI"`` matches every submodule
  named ``"Four-center ERI"``.
- A path without a wildcard must match exactly one variable. Matching none,
  *e.g.*, because of a misspelled name, or several, *e.g.*, because a suffix
  is not unique, is an error when the path is used.
- A path with a wildcard may match any number of variables, including none.

In summary:

- **Responsible for:** naming variables wherever configuration bindings are
  made or inspected, *i.e.*, in overlays and in module graphs.
- **Is not:** a place. Paths name the variables of modules, so all paths that
  reach a module bound in several places name the same variables. Paths also
  name a module where it is declared, not where a driver binds it at run
  time.

.. _designv2_module_graph:

************
Module Graph
************

A module graph is a ready-to-run calculation. It is made by resolving a module:
every submodule is bound, every driver has configured its subtree, and the
result is checked to be ready to run. If memoization is to return to PluginPlay,
its natural place is in the module graph because memoization should be done on
a calculation-by-calculation basis. Trying to have memoization double as long-
term storage was a pain point in the first design.

- **Responsible for:** being the one place where the user configures a
  calculation. Its parameters are the parameters of every module in it,
  including every driver, named by paths (see `Path`_). It
  knows each configuration binding, the rules and bindings that are
  inactive, and why the calculation is or is not ready.
- **Is not:** the module manager. Configuring a module graph changes only
  that module graph.
- **Relations:** its nodes are modules. A module bound in several places is
  one node, so a binding made on it applies in every place.

.. note::

   The first design used ``ModuleGraph`` for the *unresolved* graph of
   settings the module manager kept for each module, and ``CallGraph`` for
   the resolved one. In this design a module graph is the resolved
   calculation, and the term "call graph" is not used.

.. _designv2_constant_module:

***************
Constant Module
***************

A constant module is targeted memoization. It holds one or more entries, each
of which is a set of input bindings and the result bindings computed for
them, and the module it replaces, *i.e.*, the module that was bound to the
submodule before it. It satisfies the same property type as that module. When
it is called, it dispatches on the caller's input bindings: if they match the
input bindings of an entry, it returns that entry's result bindings;
otherwise, it calls the module it replaces with them. A submodule may be
called several times with different input bindings, so a constant module
replaces only the calls it has entries for. If no module was bound before it,
a call which matches no entry is an error.

The module a constant module replaces may itself be a constant module, so
constant modules nest. A nest behaves like one constant module which holds
the entries of all of them. When two hold an entry for the same input
bindings, the outermost one wins.

- **Responsible for:** letting a result be used wherever a module can be, so
  that a result can configure another calculation by being bound to a
  submodule, without returning that result for the wrong inputs.
- **Is not:** general memoization. It compares input bindings only where a
  driver or the user put it, and it does not remember the results of the
  calls it passes on (see P2 of :ref:`designv2_statement_of_need`). Nor is it
  a way to bind an input. Input bindings are always made by the caller.
- **Relations:** the module it replaces is already in the module graph, so
  binding a constant module adds no module that can run.

.. _designv2_invariants:

**********
Invariants
**********

The design keeps these true at all times:

#. Modules are immutable. Applying an overlay makes a new module.
#. A module satisfies exactly one property type.
#. Configuration bindings change only through overlays. Call bindings are made
   only by callers and modules.
#. Only drivers change the configuration bindings of the modules below them.
#. A driver binds at run time only its own submodules and constant modules,
   so every module that can run is a node of the module graph before the
   run.
#. When several configuration bindings are made for the same variable, the
   one that wins is decided by the fixed order of importance in
   `Variables and Bindings`_.
#. A user's binding beats a driver's.
#. Everything a user can do from C++, a user can do from Python, with the
   same meaning.

.. _copy-on-write idiom: https://nwchemex.github.io/author/idioms/copy_on_write/
