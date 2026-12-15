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
P2, *etc.*). No API is designed here. An operation which is not trivial ends
with pseudocode, written in terms of the concepts. The pseudocode shows what
the operation does, not how it is called from C++ or Python. Every step that
changes a module makes a new module, since modules are immutable.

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

Say we're making the module for :math:`g` in the motivating example of
:ref:`designv2_statement_of_need`. In pseudocode, defining its module
implementation would look like this:

.. code-block:: text

   module implementation "Iterate"
      satisfies    property type "Solve"
      parameter    "Tolerance", a real number, default 1e-6
      submodule    "Guess", of property type "Guess",
                   default the module with key "Zero guess"
      submodule    "f", of property type "Evaluate"
      description  ...
      citations    ...

      run(input bindings, parameter bindings, submodule bindings)
         x = run "Guess" with (problem)
         repeat
            x = update x using run "f" with (problem, x)
         until the change in x is below "Tolerance"
         return result bindings (x)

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
    returns an overlay. It can not read input bindings (see
    `Configure a Subtree`_).
  - The code which computes the results may also rewire the driver's
    submodules, binding only the driver's own submodules and constant
    modules (see `Rewire at Run Time`_).
  - Before either makes an overlay, it may inspect the bindings of the
    driver's subtree. If a change it needs has no target, it throws; if an
    optional change has no target, it leaves the change out.
  - A user's binding always beats the driver's. If the driver's results
    would be wrong when the user overrides one of its bindings, the driver
    checks for that when it runs, and throws.
  - A module implementation which is not a driver implementation can do
    neither.

The algorithm described in :ref:`designv2_statement_of_need` encompasses
the :math:`g` and :math:`f` modules and is a driver charged with configuring
:math:`f` based on the user's preferences. In pseudocode, the driver
implementation would look like:

.. code-block:: text

   driver implementation "Optimizer"
      # everything a module implementation declares, e.g.,
      parameter    "Method for f", default "A"
      submodule    "g", of property type "Solve"

      configure(parameter bindings, view of the subtree) -> overlay
         # see Configure a Subtree

      run(input bindings, parameter bindings, submodule bindings)
         # may rewire its submodules, see Rewire at Run Time
         if a binding of the user makes the results wrong: throw
         return result bindings

Define a Plugin
===============

- **Actor:** a developer.
- **Takes / gives:** module implementations, each with a key, and variants /
  a plugin.
- **Rules:** a plugin's contents are fixed when it is distributed. A plugin
  configures modules only through its variants, never by changing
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
  holding the plugin's implementations and variants, each registered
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

Register a Variant
==================

- **Actor:** the framework, when a plugin is imported, or the user.
- **Takes / gives:** a name, the name of a base module, and an overlay / a
  variant stored under that name.
- **Rules:** the variant is derived from the base module's value when
  it is looked up, not when it is registered, so the order in which a plugin
  registers variants and changes base modules does not matter. A
  variant may be the base of another variant; a cycle is an
  error.
- **Addresses:** P5.

Say we want to declare a variant ``V`` based on a base module ``B`` and an
overlay ``O``. In pseudocode:

.. code-block:: text

   # register variant V, with base B and overlay O, in module manager MM
   MM[V] = (B, O)                        # stored as given, not applied

   look up V in MM
      if looking up B reaches V again: error # (it's a cycle)
      base = look up B in MM                 # B's current value
      return apply O to base

*************
Configuration
*************

Resolve a Module Graph
======================

- **Actor:** the user, or the framework when the user runs a module of the
  module manager directly.
- **Takes / gives:** the name of a module or variant / a module graph.
- **Rules:**

  #. Bind every submodule, following its submodule binding, which may be
     the developer's default, and looking up keys and variants in the
     module manager. A key that names no module leaves the submodule
     unbound.
  #. Let every driver configure its subtree (see `Driver Reconfiguration`_).
  #. Check that the result is ready. If it is not, resolving fails and says
     which parameters or submodules are unbound.

  Resolving does not change the module manager.

Say we want the module graph whose root is module ``N`` with overlay ``O``
applied to it. In pseudocode:

.. code-block:: text

   # Auxiliary function needed to bind submodules recursively.
   bind submodules of module M -> module
      for each submodule S of M
         if S is bound to a module X
            bind S to (bind submodules of X)
         else if S has a default key K, and MM has K
            bind S to (bind submodules of (look up K in MM))
         else
            leave S unbound
      return M

   resolve N in module manager MM, with overlay O -> module graph
      root = bind submodules of (look up N in MM)
      root = configure root with O    # see Order of Configuration
      if root is not ready
         fail, naming each unbound parameter and submodule by its path
      return module graph (N, root, O)

Note that the module graph needs ``N`` and ``O`` in case the caller wants to
change bindings again, *i.e.*, if a binding changes the module graph must be
re-resolved.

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
- **Rules:** changing a binding is applying a one-rule overlay made by the
  user. On a module graph, the module graph is resolved again, so drivers
  configure their subtrees with the new binding. A path without a wildcard
  that matches no variable, or more than one, is an error.
- **Addresses:** P5. A module graph is reconfigured by changing a binding,
  not by copying modules and their wiring.

In pseudocode:

.. code-block:: text

   change the binding at path p to value v, on module graph G
      if p has no wildcard, and matches no variable or several: error
      O = G's overlay, followed by the rule (p, v)
      return resolve G's root name N, with overlay O

   change the binding at path p to value v, on module N of MM
      MM[N] = apply the overlay [(p, v)] to MM[N]

A driver changes the bindings of its subtree by `Configure a Subtree`_,
before the calculation runs, and by `Rewire at Run Time`_, while it runs.

Apply an Overlay
================

- **Actor:** the user, a plugin, or a driver.
- **Takes / gives:** a module and an overlay / a new module.
- **Rules:**

  - Rules are applied in order. A later rule wins over an earlier one of the
    same overlay.
  - Paths match the modules as they were before the overlay, so a rule
    never matches what another rule of the same overlay inserted.
  - A rule that matches nothing is inactive: it does nothing, and it is
    reported.
  - Whether a binding the overlay makes wins over one made by someone else,
    *e.g.*, a driver or the user, is decided by the order of importance of
    configuration bindings (see :ref:`designv2_variables_and_bindings`).

In pseudocode:

.. code-block:: text

   apply overlay O, made by maker K, to module M -> module
      result = M
      for each rule (path p, value v) of O, in order
         targets = the variables of M matched by p  # N.b., M, not result
         if targets is empty
            report the rule as inactive
         for each variable t in targets
            if t's binding in result was made by someone more important than K
               leave it
            else
               bind t to v in result        # a later rule overwrites
      return result

Wrap a Submodule
================

- **Actor:** the user, a plugin, or a driver, as the value of an overlay rule.
- **Takes / gives:** a path, a module, and the name of one of that
  module's submodules / the module bound in place of each match, with the
  module that was there bound to the named submodule.
- **Rules:** the wrapping module must satisfy the property type of the place
  it is bound. Its named submodule must accept the module it wraps. Wrapping
  is how a module is put around another module, e.g., a converter between two
  type systems, or an adapter between two property types.
- **Addresses:** P4, and need 5 (wrap an existing module) of the motivating
  example.

In pseudocode, for the rule (``p``, wrap ``W`` around submodule ``"s"``) where
``W`` has a submodule ``"s"``:

.. code-block:: text

   for each submodule t matched by p
      old = the module bound to t
      bind t to (W with "s" bound to old)

**********************
Driver Reconfiguration
**********************

Configure a Subtree
===================

- **Actor:** a driver.
- **Takes / gives:** the driver's parameter bindings, and the configuration
  bindings of the modules below it / an overlay.
- **Rules:**

  - Configuring is a pure function of configuration bindings. It can not see
    input bindings, which are only made when the driver is called. It is run
    whenever a module graph is resolved, so the same configuration bindings
    always give the same overlay.
  - Before it makes its overlay, the driver may inspect its subtree, which
    shows the bindings of the user and of outer drivers (see
    `Order of Configuration`_). If a change it needs has no target, it
    throws. If an optional change has no target, it leaves the change out.
  - The driver can not see what the drivers below it will change (see
    `Conflicting Reads and Writes`_). A decision which depends on that is
    made at run time instead (see `Rewire at Run Time`_).

In pseudocode, for the driver of the walkthrough below, assume that the driver
is trying to set the submodule ``"**/f"`` and the parameter ``"**/Log level"``
such that the submodule is a required change and the parameter is optional:

.. code-block:: text

   configure(parameter bindings, view of the subtree) -> overlay
      O = empty overlay
      if the view matches no "**/f": throw   # a change it needs
      add the rule ("**/f", the module named by "Method for f") to O
      if the view matches "**/Log level"     # an optional change
         add the rule ("**/Log level", "quiet") to O
      return O

Note this returns the overlay to apply in the driver's run method. Since the
driver's overlay is internal to the driver it is not recorded in the Module
Manager or added to the subtree's overlay.

Order of Configuration
----------------------

A driver *D* is configured with the rules that outer drivers and the user
have already applied above it:

#. Those rules are applied to *D*'s subtree, so *D* sees what an outer
   driver or the user bound, *e.g.*, a parameter of *D*, or a submodule
   below it.
#. *D* configures its subtree, reading those bindings, and its overlay is
   applied.
#. The rules from above are applied again over the result. The outer driver,
   or the user, wins, and its paths also match modules that *D* just
   bound.
#. The children of *D* are configured the same way, with the rules from above
   and *D*'s overlay.

In pseudocode, where ``R`` are the overlays from above, *i.e.*, the user's
overlay at the root:

.. code-block:: text

   configure module M with overlays R from above -> module
      M = apply R to M
      if M is a driver
         O = configure of M (its parameter bindings, a view of its subtree)
         record the bindings that configure read
         M = apply R to (apply O to M)       # R wins over O
         R = O followed by R                 # so that R still wins below
      for each submodule S of M
         bind S to (configure (the module bound to S) with R)
      return M

Conflicting Reads and Writes
----------------------------

A driver that reads a configuration binding which its own overlay, or the
overlay of a driver below it, changes, would see a value which its overlay then
replaces. Resolving records the bindings each driver reads and reports such a
conflict as an error.

In pseudocode, once every driver has configured its subtree:

.. code-block:: text

   for each driver D, and each binding b that D's configure read
      if b's value now differs from the value D read
         error: D read b, and D or a driver below it changed b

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
- **Takes / gives:** one of the driver's submodules and an overlay / a new
  module, which the driver may run.
- **Rules:**

  - The overlay may bind only the driver's own submodules and constant
    modules. Every module it binds is therefore already in the module graph,
    where its configuration bindings can be inspected and changed.
  - The new module is resolved like a module graph: the drivers below it
    configure their subtrees again, in the `Order of Configuration`_, and a
    result that is not ready is an error. A driver can not make, at run
    time, a configuration which resolving would not allow.
  - The new module is used only by the driver's call. Other users of the
    submodule see it unchanged.
  - Before it makes the overlay, the driver may inspect the submodule, whose
    configuration is final. If a change it needs has no target, it throws;
    if an optional change has no target, it leaves the change out.
  - The overlay is the driver's, so a user's binding beats it. If that would
    make the driver's results wrong, the driver checks the new module, and
    throws.
- **Addresses:** need 1 (two different configurations) of the motivating
  example in :ref:`designv2_statement_of_need`.

In pseudocode, inside the run of driver ``D``, where ``R`` are the overlays
from above ``D``:

.. code-block:: text

   S  = the module bound to D's submodule "g"
   O  = an overlay D makes from data
   if a rule of O binds a module that is neither one of D's submodules
      nor a constant module: error
   S2 = configure (apply O to S) with overlays R  # see Order of Configuration
   if S2 is not ready: error
   if a binding of the user in S2 makes D's results wrong: throw
   record in the run trace that D bound S2 in place of S
   r  = run S2 with (inputs)                      # only this call uses S2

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

In pseudocode:

.. code-block:: text

   bind entries E as a module, at the submodule at path p
      X = the module bound at p, or nothing   # X may be a constant module
      bind p to the constant module (E, X)

   run constant module (E, X) with input bindings I
      if E has an entry (I_e, results_e) with I_e equal to I
         record in the run trace that the constant module answered
         return results_e
      if X is nothing: error
      record in the run trace that the call was passed on
      return run X with I                     # the results are not stored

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

In pseudocode, inside the run of driver ``D``:

.. code-block:: text

   I_x = the input bindings the submodules will call X with
   x   = run X with I_x
   C   = the constant module ({(I_x, x)}, X)
   O   = for each path p of a submodule that needs it, the rule (p, C)
   S2  = rewire D's submodule "g" with O        # see Rewire at Run Time
   r   = run S2 with (inputs)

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

In pseudocode, inside the run of driver ``D``, whose submodule
``"Step"`` takes ``(problem, state)`` and returns the new state:

.. code-block:: text

   step  = rewire D's submodule "Step", binding the values which do not
           change as constant modules        # see Share an Intermediate
   state = the initial state, from the inputs
   repeat
      state = run step with (problem, state)
   until state is converged
   return the result bindings, from state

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
    by one overlay rule, whose path matches each of them with a wildcard.
- **Addresses:** P6.

In pseudocode:

.. code-block:: text

   # a choice from a parameter, made by a driver configuring its subtree
   configure(parameter bindings, view of the subtree) -> overlay
      return [("**/f", the module named by "Method for f")]

   # a choice from the inputs, made by a module written for it
   implementation "Dispatch on type"
      submodule "For T1", and submodule "For T2"
      run(input bindings, ...)
         if x is of type T1: return run "For T1" with (x)
         if x is of type T2: return run "For T2" with (x)
         error: no module for the type of x

   # a parameter shared by the dispatched-to modules
   the rule ("Dispatch on type/**/Tolerance", 1e-8)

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
     - `Change a Binding`_, `Register a Variant`_,
       `Rewire at Run Time`_
   * - P6. Dispatch modules
     - `Dispatch`_, `Configure a Subtree`_, `Apply an Overlay`_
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
      g2 = rewire g with the overlay
              bind every "Tolerance"  to the accurate tolerance
              bind "Guess"            to constant(x1)
              wrap every "f"          with "Correction"
      x* = run g2(problem)                    the accurate pass
      return x*

The crude pass is unchanged by the rewiring. Because "Correction" wraps
whichever module was bound to "f", it uses method "B" without being told.
The run trace shows where the accurate pass's modules were bound.
