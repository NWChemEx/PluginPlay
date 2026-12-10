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

.. _designv2_operations:

###################
Required Operations
###################

This page lists the operations the second design must support, using the
pieces defined in :ref:`designv2_concepts`. The operations are grouped by the
stage at which they happen:

- **distribution**, when developers write a plugin, up to the point the
  plugin is distributed;
- **import**, when plugins are imported;
- **configuration**, before a calculation runs;
- **driver reconfiguration**, when drivers configure their subtrees; and
- **execution**, while a calculation runs.

A stage is defined by who decides, not by when code runs. For example, a user
who defines a module implementation in a Python script performs a
distribution operation, although the definition, the import, and the
calculation happen in one session.

Each operation says who performs it (its *actor*), what it takes and gives,
the rules it follows, and which of the pain points in
:ref:`designv2_statement_of_need` it addresses, by their identifiers (P1,
P2, *etc.*). No API is designed here.

.. figure:: images/actor_diagram.excalidraw.png
   :align: center
   :alt: The developer, user, framework, and driver, with arrows labeled by
         the operations each performs, pointing at the pieces they act on.

   The actors and the operations they perform. Each arrow points from an
   actor to the piece its operations act on. A piece's color is the stage at
   which it is made.

************
Distribution
************

Declare a Property Type
=======================

- **Actor:** a developer.
- **Takes / gives:** the names and types of its inputs and results, and,
  optionally, a property type to derive it from / a property type.
- **Rules:** a derived property type has the fields of its base followed by
  the fields it adds. Deriving is a way to declare fields: a module of a
  derived property type is not run as its base (see
  :ref:`designv2_property_type`, and
  :ref:`designv2_upcasting_property_types` for a proposal that enables it).
  An input is a value every caller has. A value that only some
  implementations need is a parameter of those implementations.

Define a Module Implementation
==============================

- **Actor:** a developer.
- **Takes / gives:** the property type it satisfies; its parameters, and its
  submodules with the property types they must satisfy, each with an
  optional default binding; its description and citations; and the code
  which computes the result bindings from the input bindings / a module
  implementation.
- **Rules:** an implementation satisfies exactly one property type. A
  default submodule binding names a module by its key, which may be a module
  of another plugin, and is looked up when a module graph is resolved. The
  implementation does not change after it is defined.
- **Addresses:** P7.

Define a Driver Implementation
==============================

A driver implementation is a module implementation, so everything in
`Define a Module Implementation`_ applies. This section lists only what a
driver adds.

- **Actor:** a developer.
- **Takes / gives:** what a module implementation takes, plus the code which
  configures the driver's subtree / a driver implementation.
- **Rules:**

  - The configuring code is a pure function: it reads the driver's parameter
    bindings, and the configuration bindings of the modules below it, and
    returns a patch. It can not read input bindings (see
    `Configure a Subtree`_).
  - The code which computes the results may also rewire the driver's
    submodules, binding only the driver's own submodules and constant
    modules (see `Rewire at Run Time`_).
  - Before either makes a patch, it may inspect the bindings of the
    driver's subtree. If a change it needs has no target, it throws; if an
    optional change has no target, it leaves the change out.
  - A user's binding always beats the driver's. If the driver's results
    would be wrong when the user overrides one of its bindings, the driver
    checks for that when it runs, and throws.
  - A module implementation which is not a driver implementation can do
    neither.

Define a Plugin
===============

- **Actor:** a developer.
- **Takes / gives:** module implementations, each with a key, and patched
  modules / a plugin.
- **Rules:** a plugin's contents are fixed when it is distributed. A plugin
  configures modules only through its patched modules, never by changing
  modules of a module manager, so its configuration does not depend on the
  order in which plugins are imported.
- **Addresses:** P5.

******
Import
******

Import a Plugin
===============

- **Actor:** the user.
- **Takes / gives:** a plugin and a module manager / the module manager,
  holding the plugin's implementations and patched modules, each registered
  as below.
- **Rules:** importing never resolves anything, so plugins may be imported in
  any order. A default submodule binding that names another plugin's module
  is not looked up until a module graph is resolved.

Register an Implementation
==========================

- **Actor:** the framework, when a plugin is imported, or the user.
- **Takes / gives:** a module implementation and a name / a module, with the
  developer's defaults, stored under that name.
- **Rules:** a name is unique within a module manager.

Register a Patched Module
=========================

- **Actor:** the framework, when a plugin is imported, or the user.
- **Takes / gives:** a name, the name of a base module, and a patch / a
  patched module stored under that name.
- **Rules:** the patched module is derived from the base module's value when
  it is looked up, not when it is registered, so the order in which a plugin
  registers patched modules and changes base modules does not matter. A
  patched module may be the base of another patched module; a cycle is an
  error.
- **Addresses:** P5.

*************
Configuration
*************

Resolve a Module Graph
======================

- **Actor:** the user, or the framework when the user runs a module of the
  module manager directly.
- **Takes / gives:** the name of a (patched) module / a module graph.
- **Rules:**

  #. Bind every submodule, following its submodule binding, which may be
     the developer's default, and looking up keys and patched modules in the
     module manager. A key that names no module leaves the submodule
     unbound.
  #. Let every driver configure its subtree (see `Driver Reconfiguration`_).
  #. Check that the result is ready. If it is not, resolving fails and says
     which parameters or submodules are unbound.

  Resolving does not change the module manager.

Inspect a Module Graph
======================

- **Actor:** the user; or a driver, on its subtree, while it configures its
  subtree or runs.
- **Takes / gives:** a module graph, or the driver's submodules, and,
  optionally, a path / its configuration bindings; its inactive rules and
  bindings; and whether it is ready, and why not.
- **Rules:** inspecting never changes anything. The user sees the module
  graph after every driver has configured its subtree, and what drivers
  decide at run time is shown by the run trace (see
  `Record the Run Trace`_). A driver sees only its subtree.

Change a Binding
================

- **Actor:** the user, on a module of the module manager or on a module
  graph.
- **Takes / gives:** the path of a parameter and a value, or of a
  submodule and a module / a module or module graph with that configuration
  binding changed.
- **Rules:** changing a binding is applying a one-rule patch made by the
  user. On a module graph, the module graph is resolved again, so drivers
  configure their subtrees with the new binding. A path without a wildcard
  that matches no variable, or more than one, is an error.
- **Addresses:** P5. A module graph is reconfigured by changing a binding,
  not by copying modules and their wiring.

A driver changes the bindings of its subtree by `Configure a Subtree`_,
before the calculation runs, and by `Rewire at Run Time`_, while it runs.

Apply a Patch
=============

- **Actor:** the user, a plugin, or a driver.
- **Takes / gives:** a module and a patch / a new module.
- **Rules:**

  - Rules are applied in order. A later rule wins over an earlier one of the
    same patch.
  - Paths match the modules as they were before the patch, so a rule
    never matches what another rule of the same patch inserted.
  - A rule that matches nothing is inactive: it does nothing, and it is
    reported.
  - Whether a binding the patch makes wins over one made by someone else,
    *e.g.*, a driver or the user, is decided by the order of importance of
    configuration bindings (see :ref:`designv2_variables_and_bindings`).

Wrap a Submodule
================

- **Actor:** the user, a plugin, or a driver, as the value of a patch rule.
- **Takes / gives:** a path, a module, and the name of one of that
  module's submodules / the module bound in place of each match, with the
  module that was there bound to the named submodule.
- **Rules:** the wrapping module must satisfy the property type of the place
  it is bound. Its named submodule must accept the module it wraps. Wrapping
  is how a module is put around another module, e.g., a converter between two
  type systems, or an adapter between two property types.
- **Addresses:** P4, and need 5 (wrap an existing module) of the motivating
  example.

**********************
Driver Reconfiguration
**********************

Configure a Subtree
===================

- **Actor:** a driver.
- **Takes / gives:** the driver's parameter bindings, and the configuration
  bindings of the modules below it / a patch.
- **Rules:**

  - Configuring is a pure function of configuration bindings. It can not see
    input bindings, which are only made when the driver is called. It is run
    whenever a module graph is resolved, so the same configuration bindings
    always give the same patch.
  - Before it makes its patch, the driver may inspect its subtree, which
    shows the bindings of the user and of outer drivers (see
    `Order of Configuration`_). If a change it needs has no target, it
    throws. If an optional change has no target, it leaves the change out.
  - The driver can not see what the drivers below it will change (see
    `Conflicting Reads and Writes`_). A decision which depends on that is
    made at run time instead (see `Rewire at Run Time`_).

Order of Configuration
----------------------

A driver *D* is configured with the rules that outer drivers and the user
have already applied above it:

#. Those rules are applied to *D*'s subtree, so *D* sees what an outer
   driver or the user bound, *e.g.*, a parameter of *D*, or a submodule
   below it.
#. *D* configures its subtree, reading those bindings, and its patch is
   applied.
#. The rules from above are applied again over the result. The outer driver,
   or the user, wins, and its paths also match modules that *D* just
   bound.
#. The children of *D* are configured the same way, with the rules from above
   and *D*'s patch.

Conflicting Reads and Writes
----------------------------

A driver that reads a configuration binding which its own patch, or the
patch of a driver below it, changes, would see a value which its patch then
replaces. Resolving records the bindings each driver reads and reports such a
conflict as an error.

*********
Execution
*********

Run a Module Graph
==================

- **Actor:** the user, or a module calling a submodule.
- **Takes / gives:** a module graph and the input bindings of a property
  type / the result bindings of the property type, and a run trace.
- **Rules:** a module graph that is not ready can not be run. Running never
  changes the module graph or the module manager.

Rewire at Run Time
==================

- **Actor:** a driver, while it runs.
- **Takes / gives:** one of the driver's submodules and a patch / a new
  module, which the driver may run.
- **Rules:**

  - The patch may bind only the driver's own submodules and constant
    modules. Every module it binds is therefore already in the module graph,
    where its configuration bindings can be inspected and changed.
  - The new module is resolved like a module graph: the drivers below it
    configure their subtrees again, in the `Order of Configuration`_, and a
    result that is not ready is an error. A driver can not make, at run
    time, a configuration which resolving would not allow.
  - The new module is used only by the driver's call. Other users of the
    submodule see it unchanged.
  - Before it makes the patch, the driver may inspect the submodule, whose
    configuration is final. If a change it needs has no target, it throws;
    if an optional change has no target, it leaves the change out.
  - The patch is the driver's, so a user's binding beats it. If that would
    make the driver's results wrong, the driver checks the new module, and
    throws.
- **Addresses:** need 1 (two different configurations) of the motivating
  example in :ref:`designv2_statement_of_need`.

Bind a Result as a Module
=========================

- **Actor:** a driver, or the user.
- **Takes / gives:** one or more entries, each a set of input bindings and the
  result bindings computed for them, and the module bound to the submodule
  the results will replace / a constant module.
- **Rules:**

  - The constant module satisfies the property type of the module it
    replaces.
  - When it is called with the input bindings of one of its entries, it
    returns that entry's result bindings. When it is called with other input
    bindings, it calls the module it replaces, so a submodule which is called
    several times with different inputs gets stored results only for the
    calls there are entries for. A result is never returned for the wrong
    inputs.
  - If no module was bound to the submodule, a call which matches no entry is
    an error.
  - The module replaced may itself be a constant module, so binding a result
    where a constant module is already bound nests the two. The outer one is
    checked first, so its entry wins when both hold one for the same input
    bindings.
  - Input bindings are compared only in the constant module, and the results
    of the calls it passes on are not remembered.
  - The run trace records, for each call, whether the constant module
    returned its result bindings or called the module it replaces.
- **Addresses:** P1, P2, and need 3 (a result used as an input) of the
  motivating example.

Share an Intermediate
=====================

- **Actor:** a driver.
- **Takes / gives:** a module which computes an intermediate, and the
  paths of the submodules that need it / the driver's subtree, with the
  intermediate bound once in every place.
- **Rules:** the driver runs the module once, binds its result as a constant
  module, and rewires its subtree to use it. This is a use of `Bind a Result
  as a Module`_ and `Rewire at Run Time`_, not an operation of its own.
- **Addresses:** P1, and P2, since memoization is applied only to the one
  call the driver chose, not to the whole module graph.

Thread State Across Iterations
==============================

- **Actor:** a driver which iterates.
- **Takes / gives:** a module whose property type takes the state as an input
  and returns the new state as a result / the state after each iteration.
- **Rules:** the state is an ordinary input and result. The driver keeps it
  between iterations and passes it back in. Values which are expensive to
  build but do not change, are bound once, as constant
  modules, as in `Share an Intermediate`_. State values may be handles to
  objects of other libraries, so they must be cheap to copy.
- **Addresses:** P3

Dispatch
========

- **Actor:** a driver.
- **Takes / gives:** a choice among modules / the chosen module.
- **Rules:**

  - A choice made from a *parameter* is a driver configuring its subtree.
  - A choice made from the *inputs*, *e.g.*, the type of an input, is made
    by a module written for it. See :ref:`designv2_dispatch_tables` for a
    proposed module implementation, shipped with PluginPlay, which makes
    such modules declarative.
  - A parameter that the dispatched-to modules share is bound on all of them
    by one patch rule, whose path matches each of them with a wildcard.
- **Addresses:** P6.

Record the Run Trace
====================

- **Actor:** the framework.
- **Takes / gives:** a running module graph / a run trace.
- **Rules:** the trace records which modules ran, which submodule bindings
  drivers made at run time, which configuration bindings were inactive in
  each place, and, when asked, the result bindings of each call.

************
Traceability
************

.. list-table::
   :header-rows: 1
   :widths: 30 70

   * - Need or pain point
     - Operations
   * - Need 1. Two different configurations
     - `Rewire at Run Time`_
   * - Need 2. Wiring chosen by a setting
     - `Configure a Subtree`_, `Order of Configuration`_
   * - Need 3. A result used as an input
     - `Bind a Result as a Module`_
   * - Need 4. One place to set every setting
     - `Inspect a Module Graph`_, `Change a Binding`_
   * - Need 5. Wrap an existing module
     - `Wrap a Submodule`_
   * - P1. Shared intermediates
     - `Share an Intermediate`_, `Bind a Result as a Module`_
   * - P2. Memoization
     - `Bind a Result as a Module`_, `Share an Intermediate`_,
       `Thread State Across Iterations`_
   * - P3. State across calls
     - `Thread State Across Iterations`_
   * - P4. Type conversion
     - `Wrap a Submodule`_, `Share an Intermediate`_
   * - P5. Copying to reconfigure
     - `Change a Binding`_, `Register a Patched Module`_,
       `Rewire at Run Time`_
   * - P6. Dispatch modules
     - `Dispatch`_, `Configure a Subtree`_, `Apply a Patch`_
   * - P7. Modules with several property types
     - `Define a Module Implementation`_, `Bind a Result as a Module`_,
       `Wrap a Submodule`_

The needs are those of the motivating example in
:ref:`designv2_statement_of_need`.

***************************************
Walkthrough: Crude, then Accurate
***************************************

The iterative optimization of :ref:`designv2_statement_of_need`, can be seen as
a sequence of the operations above. The key pieces:

- "Optimizer" is the driver module. It has a ``"Method for f"`` parameter that
  controls the mathematical form of :math:`f`. We'll assume that the choices for
  :math:`f` are given by strings like "A", "B", *etc.*. We'll assume it defaults
  to "A". The driver's submodules are "g", and "Correction".
- The user wants to run method "B" for :math:`f`.
- Modules that can be used for "g" take the same inputs as "Optimizer", get the
  guess from their own "Guess" submodule, have a "Tolerance" parameter to
  control convergence, and return the result of calling :math:`f` with the
  converged guess.
- We'll assume "g" is bound with the crude "Tolerance" value and the tight
  value is derived from it, e.g., its say a factor of 10 tighter. This avoids
  us needing to have the user provide both values.
- Modules that can be used for "Correction" wrap an :math:`f` module and refine
  the answer somewhat, e.g., via an extrapolation.

The pseudocode:

.. code-block:: text

   resolve "Optimizer"
      Optimizer configures its subtree: binds every "f" to the module
         named by "Method for f" (default "A")

   bind parameter "Method for f" to "B"       (resolved again)

   run Optimizer(problem)
      x1 = run g(problem)                     the crude pass, as configured
      g2 = rewire g with the patch
              bind every "Tolerance"  to the accurate tolerance
              bind "Guess"            to constant(x1)
              wrap every "f"          with "Correction"
      x* = run g2(problem)                    the accurate pass
      return x*

The crude pass is unchanged by the rewiring. Because "Correction" wraps
whichever module was bound to "f", it uses method "B" without being told.
The run trace shows where the accurate pass's modules were bound.
