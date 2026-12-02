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

.. _call_graph_class_design:

###############################################
Designing the ModuleGraph and CallGraph Classes
###############################################

This page describes the two classes that hold the settings of a call graph:
``ModuleGraph``, which the ``ModuleManager`` keeps for each of its modules,
and ``CallGraph``, which resolving a module produces. The ``CallGraph`` is
where a user configures and runs a calculation.

.. note::

   This design is implemented, except that a condition of a driver can only
   test the driver's own inputs so far (see :ref:`driver_design`).

****************************************
What are the ModuleGraph and CallGraph?
****************************************

Both classes are graphs (see :ref:`call_graph_design`):

- **Nodes** identify callables, *i.e.*, modules and drivers. A node holds the
  module's implementation (its ``ModuleBase``), the key of the module in the
  ``ModuleManager``, and the module's settings. It also records the
  module-specific inputs and the results the module declares. Module-specific
  inputs are the inputs that are not inputs of a property type the module
  satisfies.
- **Edges** go from a module to the modules bound to its submodules. Each
  edge is labeled with the key of the submodule, *e.g.*, ``"Fock builder"``.
  A module bound to several submodules is one node with several incoming
  edges, so the graph is a directed acyclic graph rather than a tree.

The two classes differ in what they are for:

- A ``ModuleGraph`` is *unresolved*. The ``ModuleManager`` makes one for each
  module it holds. Its root node is that module, and its edges link to the
  ``ModuleGraph`` objects of the modules bound to its submodules. A change to
  a module's settings is made to its ``ModuleGraph``.
- A ``CallGraph`` is *resolved*. ``ModuleManager::resolve`` merges the
  ``ModuleGraph`` of a module with the graphs it links to, applies the wiring
  of every driver in the result, and checks that the result is ready to run.
  A ``CallGraph`` holds everything needed to run it. Its settings are the
  union of the module-specific inputs of every node and the settings of every
  driver, so it is the one place where a user configures a calculation.

Using PluginPlay becomes three steps:

.. code-block:: c++

   // 1. Resolve the module (or driver) into a call graph
   auto cg = mm.resolve("QCUP SCF");

   // 2. Configure the call graph
   cg.change_input("DFT Functional", "SVWN3");
   cg.change_input("J builder/Threshold", 1.0e-12);

   // 3. Run the call graph, which locks it
   auto e = cg.run_as<simde::AOEnergy>(aos, sys);

``ModuleManager::run_as`` and ``Module::run_as`` keep working. They do the
three steps for the user, without the second.

**************************
Why Do We Need the Graphs?
**************************

Settings Have No Owner
======================

Today a ``ModulePIMPL`` copies the inputs and submodule requests of its
``ModuleBase`` when it is made, and every later change overwrites the copy.
After a plugin sets a default and the user changes it, nothing records which
of them set the value, although :ref:`module_manager_design` asks for
configurations stored as differences so that provenance can be recorded.

Drivers Fight the One-Stop Shop
===============================

Drivers (see :ref:`driver_design`) were added so that one module could be the
one place a user sets the settings of a whole call graph. The previous design
resolved a driver's wiring into overlay modules when the driver was locked
(see :ref:`call_graph_state_design`). That design works for one driver, but
not for nested ones:

- The QCUP SCF driver wraps the SCF driver. The SCF driver has a ``"DFT
  Functional"`` input. For the QCUP SCF driver to be a one-stop shop, it had
  to declare its own ``"DFT Functional"`` input and forward it to the SCF
  driver. Every setting of a nested driver must be declared again by every
  driver around it.
- Letting the QCUP SCF driver set modules below the SCF driver needed rules
  for reaching through a nested driver and for which driver wins. Those rules
  live in the resolution of each driver, where a user can not see them.

The problem is that the settings belong to the driver, while a user wants
them to belong to the calculation. A ``CallGraph`` holds the settings of every
driver and module in a calculation, so nesting a driver no longer hides
its settings.

Modules Are Locked to Be Run
============================

Running a module locks it, and every module below it, so that its state can
not change under it. A locked module of the ``ModuleManager`` can not be
changed afterwards, so trying other settings means copying modules. Since the
state lives in the modules, this is the only way to protect it.

When the state of a run lives in a ``CallGraph``, locking the ``CallGraph``
protects the run, and the ``ModuleManager``'s modules are never locked.

Mistakes Are Found Late
=======================

A driver's wiring requests are checked when the driver is locked, *i.e.*,
when it is run. A typo in a setting, or a setting that has no effect, is found
only then. A ``CallGraph`` checks a setting when it is made, against the call
graph that will run, and can be inspected before anything is run.

**************
Considerations
**************

#. **One place for the user.**

   - The settings of every module and driver in a calculation are settings
     of the ``CallGraph``. A user does not need to know which module, or
     which driver, a setting belongs to.

#. **Settings are addressable.**

   - A setting is addressed by its name when that name is unique, and by a
     path otherwise.
   - An address that matches no setting, or several, is an error as soon as
     it is used.

#. **Settings have provenance.**

   - Every value records who set it: the module's developer, a plugin, a
     driver, or the user. Values that are overridden are kept.
   - Who wins is decided by one precedence rule, which is the same for every
     setting.

#. **Modules hold only what their developer set.**

   - A module's implementation is never changed after it is made, so every
     module of a type can share it.

#. **The ModuleManager's modules are not changed by resolving or running.**

   - Configuring a ``CallGraph`` changes only that ``CallGraph``. The
     ``ModuleManager``'s modules can still be changed, resolved, and run
     afterwards.

#. **Running locks the CallGraph, not the modules.**

   - A ``CallGraph`` can not change while it runs, or after.
   - No module of the ``ModuleManager`` is ever locked.

#. **Sharing is preserved.**

   - A module bound to several submodules is one node, so it runs, memoizes,
     and is configured as one module.

#. **Drivers compose.**

   - The settings of nested drivers are all settings of the ``CallGraph``.
     A driver does not re-declare the settings of the drivers below it.

#. **Resolving checks readiness.**

   - A ``CallGraph`` that is returned is ready to run. Resolving a module that
     is not ready fails, and says why.

#. **Existing code keeps working.**

   - ``ModuleManager::run_as`` and ``Module::run_as`` work as they do today.
   - The ``run_`` of every module is unchanged.
   - Memoization stays correct, and results are shared between calls with
     the same state.

#. **Python.**

   - Users configure and run a ``CallGraph`` from Python as from C++.

********
Strategy
********

The design has four kinds of objects:

.. list-table::
   :header-rows: 1
   :widths: 20 35 45

   * - Object
     - Holds
     - Made by
   * - ``ModuleBase``
     - The developer's settings
     - The module's constructor
   * - ``ModuleGraph``
     - The settings of plugins and users, with their provenance, and links
       to other module graphs
     - The ``ModuleManager``, when a module is added
   * - ``CallGraph``
     - A merged, self-contained copy of the module graphs below a module,
       plus the settings of drivers, and the user's settings for this
       calculation
     - ``ModuleManager::resolve``
   * - Materialized ``Module``
     - The resolved state of one node, locked
     - ``CallGraph::lock``

``Module`` stays the class a user holds and a module's ``run_`` calls. A
``Module`` from the ``ModuleManager`` points to its ``ModuleGraph``. A
materialized ``Module`` holds the resolved state of a node.

Storing Settings
================

Developer Settings
------------------

``ModuleBase``, and so ``DriverBase``, hold only what the module's developer
declared: the property types, the inputs and their defaults, the submodules
and their property types, the results, the description, the citations, and,
for a driver, the developer's ``CallGraphRequest``. Nothing changes them after
the constructor.

``ModulePIMPL`` no longer copies the inputs and submodule requests of the
``ModuleBase``. A ``ModulePIMPL`` of a module from the ``ModuleManager`` holds a
``std::shared_ptr`` to its ``ModuleGraph``, the pointer to its cache, and its
timer.

Provenance
----------

Every value of a setting in a ``ModuleGraph`` or ``CallGraph`` is stored with
its *source*. The sources, from lowest to highest precedence, are:

.. list-table::
   :header-rows: 1
   :widths: 25 35 40

   * - Source
     - Set with
     - Stored in
   * - Developer
     - ``add_input``, ``set_default``, ``add_submodule``, in the module's
       constructor
     - ``ModuleBase``. The node reads it from there.
   * - Plugin (named)
     - ``ModuleMap::change_input`` and ``ModuleMap::change_submod`` in the
       plugin's constructor, and ``default_submod_from`` records
     - The ``ModuleGraph``
   * - Driver (named by its path)
     - The driver's wiring requests: ``set_target``, ``when``,
       ``wire_memoization``, and submodule defaults
     - The ``CallGraph``, when it is resolved
   * - User, on a module
     - ``ModuleManager::change_input`` and ``change_submod``, and
       ``Module::change_input`` and ``change_submod``
     - The ``ModuleGraph``
   * - User, on a call graph
     - ``CallGraph::change_input`` and ``turn_off_memoization``
     - The ``CallGraph``

The value of a setting is the value of its highest source. Within the driver
source, an enclosing driver wins over a driver nested inside it (see
`Applying Driver Wiring`_). A user's setting always wins: the user's choice is
the reason the setting is there.

Values that lose are kept, not overwritten. ``CallGraph::at`` shows the value
that wins, its source, and the values it overrode, so a user can see, *e.g.*,
that a threshold is the plugin's default rather than the user's, or that the
user overrode what a driver asked for.

A setting has three kinds:

- an *input* value;
- a *submodule binding*, *i.e.*, the module an edge points to; and
- a *memoization flag*, *i.e.*, whether the module memoizes.

Every kind has provenance, and the same precedence rule applies to all three.

The ModuleGraph Class
=====================

A sketch:

.. code-block:: c++

   class ModuleGraph {
   public:
       // Settings of the root node, written with the user source
       void change_input(const type::key& input_key, AnyField value);
       void change_submod(const type::key& callback_key,
                          std::shared_ptr<ModuleGraph> submod);
       void turn_off_memoization();

       // The same, written with the plugin source (used by ModuleMap)
       void change_input(const type::key& input_key, AnyField value,
                         source_type source);
       // ...

       // Read-only views of the root node's settings, with provenance
       const setting_type& input(const type::key& input_key) const;
       const setting_type& submod(const type::key& callback_key) const;

       // Merge with the linked graphs, apply driver wiring, and check
       CallGraph resolve() const;
   };

- **Made when a module is added.** ``ModuleManager::add_module`` and
  ``ModuleMap::add_module`` make a ``ModuleGraph`` for the new module, whose
  root node is that module. A plugin's modules get their graphs when the
  plugin adds them to its ``ModuleMap``, so the plugin's settings can be
  recorded before the plugin is loaded.
- **Links, not copies.** An edge whose submodule is bound holds a
  ``std::shared_ptr`` to the ``ModuleGraph`` of the module bound to it. A
  change to a module is therefore seen the next time any module above it is
  resolved. An unbound submodule is an edge with no target.
- **The source of a change follows the API.** Functions of ``ModuleMap``,
  which a plugin's constructor calls, write the plugin source. Functions of
  the ``ModuleManager`` and ``Module``, which a user calls, write the user
  source. ``wire_defaults`` applies ``default_submod_from`` records with the
  plugin source.
- **Finding modules by key.** A driver's wiring requests, and the defaults of
  its submodules, name modules by key. A ``ModuleGraph`` made by a
  ``ModuleManager`` holds a non-owning reference to it, and uses it to find
  those modules when it is resolved. The ``ModuleManager`` owns its module
  graphs, so the reference can not dangle.
- **Copies.** ``ModuleManager::copy_module`` copies the root node of the
  ``ModuleGraph``, with its sources, and keeps its links. The copy shares the
  ``ModuleBase``. Copying a ``Module`` copies its root node the same way.
- **Modules outside a ModuleManager.** A ``Module`` made directly from a
  ``ModuleBase``, *e.g.*, in a unit test, owns a ``ModuleGraph`` of its own,
  with no ``ModuleManager``. It is configured and run as today. Resolving a
  driver in such a graph throws if the driver's requests name a module that
  is not linked, since there is nowhere to look for it, which is today's rule
  for drivers run outside the ``ModuleManager``.

Resolving a Module
==================

``ModuleManager::resolve(key)`` returns ``at(key)``'s ``ModuleGraph`` resolved,
*i.e.*, ``ModuleGraph::resolve()``. Resolving has three steps.

Merging
-------

Resolving starts at the root node and follows the links, recursively, making
one node of the ``CallGraph`` for each ``ModuleGraph`` it reaches. Two edges
that link to the same ``ModuleGraph`` lead to the same node, which preserves
sharing. A cycle is an error.

A node copies the settings of its ``ModuleGraph`` with their sources. The
values are shared, not copied: a value is immutable once set, and is shared by
every graph that holds it until one of them sets a new value, *i.e.*, the
values follow the
`copy-on-write <https://nwchemex.github.io/author/idioms/copy_on_write/>`__
idiom. A large input, *e.g.*, a basis set, is therefore stored once however
many graphs hold it.

A driver may bind a module that its ``ModuleGraph`` does not link to, *e.g.*, a
module named by ``set_submod`` in a branch of a conditional chain, or the
default of one of its submodules. Merging finds every such module by key and
merges it too, including the modules of branches that are not taken. The
``CallGraph`` therefore holds every module its settings can switch to, and
never needs the ``ModuleManager`` again.

Applying Driver Wiring
----------------------

The wiring requests of each driver in the graph (see :ref:`driver_design`) are
then added to the ``CallGraph``, with the driver source:

- the ``set_target`` requests become *links* from an input or submodule of the
  driver to its targets;
- each conditional chain becomes a rule which, given the settings it tests,
  picks a branch and links its targets;
- ``wire_memoization`` sets the memoization flag of the nodes below the
  driver; and
- the defaults of the driver's submodules bind them, if nothing else did.

A link is not a copy of a value: the target's value is the driver's value,
whatever the driver's value is, until the link is broken (see `Settings`_).

A driver's requests apply to its *region*, *i.e.*, the nodes reachable from
it. Drivers are applied **innermost first**: a driver nested in another one is
applied before it, and the driver closest to the root is applied last. A
request that sets a target an inner driver already set therefore wins. The
outer driver is the one the user chose, and so is closer to the user.

A driver's settings apply only below it. The rule is: **when a driver runs,
it copies every module below it, and applies its requests to the copies.**
The ``CallGraph`` is not changed, so a module that is also used outside the
driver runs there with its own settings, and two drivers that set a shared
module differently each run their own copy. The copies are made of the
modules that are active when the driver runs, *i.e.*, of the branches its
inputs pick then. A copy keeps its node's settings and their sources, and the
driver's requests are added with the driver source, so the usual precedence
decides which value wins. A user's setting on the node beats the driver's.
When a nested driver runs, it copies the copies its enclosing driver made,
and the enclosing driver's requests on them beat its own.

The rule says what a run computes, not how. PluginPlay may skip any copy that
can not change a result, *e.g.*, the copy of a module that is reachable only
through the driver, or of a module that the driver's requests change neither
directly nor below it. The expected implementation makes the copies that are
needed when the ``CallGraph`` is locked (see `Locking and Running`_). This
gives the same result as copying on each run: a condition never tests an
input of a property type (see :ref:`driver_design`), so the branch a driver
takes can not change during a run. Copies with the same settings share
results through memoization (see :ref:`call_graph_state_design`).

The copies are not nodes of the ``CallGraph``, so they have no addresses. A
setting of a module that is used both below a driver and outside it is one
setting, and a user who changes it changes it in both places (see
`Settings`_).

Checking Readiness
------------------

Last, resolving checks that the ``CallGraph``, with the branches its current
settings pick, is ready to run. It fails, listing every problem, if:

- a submodule of a node in the graph is unbound;
- a module-specific input has no value and is not optional;
- a wiring request names a key that the ``ModuleManager`` does not have (a
  qualified key whose plugin is not loaded is treated as an inactive request,
  as in :ref:`driver_design`); or
- a wiring request marked ``required()`` is inactive, or overridden by the
  user. The message names the request and the setting that overrode it.

A wiring request whose target is not in the driver's region is *inactive*. It
is recorded, not an error, as described in :ref:`driver_design`. Inputs of a
property type are not checked, since they are given when the graph is run.

The CallGraph Class
===================

A sketch:

.. code-block:: c++

   class CallGraph {
   public:
       // Settings
       setting_list settings() const;
       setting_view at(const address_type& address) const;
       void change_input(const address_type& address, AnyField value);
       void turn_off_memoization(const address_type& address);
       void split(const address_type& node_address);
       inactive_list inactive_settings() const;

       // Structure
       node_view root() const;
       node_list nodes() const;

       // Locking and running
       void lock();
       bool locked() const noexcept;
       CallGraph unlocked_copy() const;

       template<typename PropertyType, typename... Args>
       auto run_as(Args&&... args);
       type::result_map run(type::input_map inputs);
   };

A ``CallGraph`` holds its nodes, the settings of the nodes with their sources,
the links and rules of the drivers, and what running needs from the
``ModuleManager``: the pointers to the modules' caches and the table of
fingerprints (see :ref:`call_graph_state_design`). It holds no reference to the
``ModuleManager``.

Settings
--------

Every input and memoization flag of every node, and every input of every
driver, is a setting of the ``CallGraph``. Submodule bindings are listed too,
but they are read-only: submodules are changed before resolving, through the
``ModuleManager``. The one way to switch a submodule of a ``CallGraph`` is an
input of a driver that picks a branch, whose modules were merged when the
``CallGraph`` was resolved.

A setting is *free* or *linked*:

- A setting is **linked** if, on every path to it from the root, a driver
  sets it, *i.e.*, it is the target of a ``set_target`` request, or of a
  request in a branch that is taken.
- Every other setting is **free**. The inputs of the outermost driver are
  free, and so are the module-specific inputs that no driver sets. A setting
  that a driver sets on some paths but not on others is free too, since it
  still matters outside that driver.

``CallGraph::settings()`` lists the free settings. This is the one-stop shop:
the inputs of every driver in the graph, unless an enclosing driver sets them,
and every module input that no driver sets. A linked setting is still there
and can be addressed (see `Addressing Settings`_). A user who changes a
setting that a driver sets, linked or free, overrides the driver, which
``inactive_settings()`` reports, and the value of the driver no longer reaches
it. To set a free setting only outside a driver, the user splits its node
first, so that the driver and the rest of the graph use different nodes.

Nested drivers need no special rules. In the motivating example, the QCUP SCF
driver declares no ``"DFT Functional"`` input. Where it needs the functional,
a condition of one of its chains tests the SCF driver's input directly (see
:ref:`driver_design`). The SCF driver's ``"DFT Functional"`` input is free, so
it is listed by the ``CallGraph`` of the QCUP SCF driver, and the user
writes:

.. code-block:: c++

   auto cg = mm.resolve("QCUP SCF");
   cg.change_input("DFT Functional", "SVWN3");

Addressing Settings
-------------------

An address names one setting. Its canonical form is a sequence of keys: the
keys of the edges on a path to a node, then the key of the setting on that
node. The string form joins the keys with ``/``, *e.g.*, ``"J
builder/Threshold"``. A key that contains ``/`` can be used with the sequence
form.

Consider the call graph:

.. code-block:: none

   SCF Driver
   ├── Guess ──┐
   │           ├── Fock builder ─┬── J builder   (Threshold)
   └── Loop ───┘                 └── K builder   (Threshold)
       └── Diagonalizer          (Max iterations)

The ``Fock builder`` node is shared, so ``/Guess/Fock builder`` and
``/Loop/Fock builder`` are two paths to one node. The rules are:

#. **An address is a suffix.** It matches every setting that has a path from
   the root ending in the address. ``"Max iterations"``, ``"Diagonalizer/Max
   iterations"``, and ``"Loop/Diagonalizer/Max iterations"`` all match the
   same setting.
#. **A leading** ``/`` **anchors it at the root.** ``"/Loop/Diagonalizer/Max
   iterations"`` must start at the root.
#. **Exactly one setting must match.** ``"Threshold"`` matches two settings,
   so using it is an error that lists the canonical names of both.
   ``"J builder/Threshold"`` matches one. A shared node reached by several
   paths is one match: ``"Fock builder/J builder/Threshold"`` matches through
   both paths, but names one setting.
#. **Free settings first.** An address is matched against the free settings.
   Only if no free setting matches is it matched against the linked ones. A
   driver's input therefore shadows the linked inputs it forwards to, which
   usually have the same name.
#. **Canonical names.** Listings name each setting by its shortest unique
   address: ``"Max iterations"``, ``"J builder/Threshold"``, and
   ``"K builder/Threshold"``.

Addresses name nodes, not places. Changing ``"/Guess/Fock builder/J
builder/Threshold"`` changes the one ``J builder`` node, so the ``Loop`` sees
the change too. This keeps sharing, and memoization, as they are. To configure
one place differently, the user splits the node first:

.. code-block:: c++

   cg.split("/Guess/Fock builder");            // Guess gets its own Fock builder
   cg.split("/Guess/Fock builder/J builder");  // and its own J builder
   cg.change_input("/Guess/Fock builder/J builder/Threshold", 1.0e-6);

``split`` gives the place a copy of the node, with its settings and sources.
The copy's children are still shared, until they are split too, so the
``J builder`` is split as well.

Configuring
-----------

A ``CallGraph`` is configured eagerly. Each change is checked and applied when
it is made:

- An address is resolved against the active graph, *i.e.*, the nodes that
  the current settings make reachable. An address that matches no setting, or
  several, throws at once, so typos are found before anything runs.
- Changing an input of a driver that picks a branch switches the branch at
  once, so the nodes of the new branch become active, and their settings can
  be addressed. A setting that exists only for one choice is set after that
  choice is made.
- A value set on a node that later leaves the active graph stays on the node.
  It is reported by ``inactive_settings()``, and it applies again if the node
  becomes active again.

Locking and Running
===================

``CallGraph::lock`` checks readiness again, since an input of a driver may
have switched to a branch whose modules are not ready, and fails as resolving
does. It then:

#. records the inactive settings, and throws if a ``required()`` request is
   among them;
#. *materializes* the graph: it makes one locked ``Module`` for each active
   node, and for each copy a driver needs (see `Applying Driver Wiring`_).
   A materialized module shares its node's ``ModuleBase`` and cache, holds
   the node's resolved inputs, with a copy's driver requests applied, and has
   its submodules bound to the materialized modules of the node's children;
   and
#. computes the fingerprint of each materialized module, for memoization (see
   :ref:`call_graph_state_design`).

``run_as`` and ``run`` lock the ``CallGraph`` if it is not locked, and run the
root's materialized module. A module's ``run_`` gets the materialized modules
as its submodules, and calls them with ``submods.at(key).run_as<PT>(...)``, as
today. Nothing in a module's code changes.

A locked ``CallGraph`` can not be changed. ``unlocked_copy`` returns an
unlocked copy with the same settings, which the user may configure and run
again. Since memoization keys use fingerprints, which depend only on state,
the copy reuses every result whose state did not change.

The materialized modules have their own timers, so after a run the
``CallGraph`` can report where time was spent, node by node.

Running Without a CallGraph
===========================

``ModuleManager::run_as`` and ``Module::run_as`` keep their signatures and
results:

- ``mm.run_as<PT>(key, args...)`` is ``mm.resolve(key).run_as<PT>(args...)``.
- ``Module::run_as`` on a materialized module, which is locked, runs it. This
  is how a module's ``run_`` calls its submodules.
- ``Module::run_as`` on any other module resolves the module's ``ModuleGraph``
  and runs the result. The module is not locked, and can be changed and run
  again. The ``CallGraph`` is temporary, but the results are memoized, so
  running again with the same state does not compute them again.

``Module::lock`` and ``Module::unlocked_copy`` are kept for compatibility, and
deprecated. Since a module of the ``ModuleManager`` holds no state of a run,
locking it protects nothing.

Python
======

``ModuleGraph`` and ``CallGraph`` are exported with the same functions. An
address is a string or a list of strings:

.. code-block:: python

   cg = mm.resolve("QCUP SCF")
   for setting in cg.settings():
       print(setting.name, setting.value, setting.source)

   cg.change_input("DFT Functional", "SVWN3")
   cg.change_input(["Loop", "Diagonalizer", "Max iterations"], 50)
   e = cg.run_as(simde.AOEnergy(), aos, sys)

No new ownership rules are needed: a ``CallGraph`` is a value, and its nodes
hold the ``ModuleBase`` objects by ``std::shared_ptr``, as modules do today.

***********************
Alternatives Considered
***********************

Overlay Modules
===============

The previous design kept the settings in the modules and resolved a driver's
wiring into overlay modules when the driver was locked (see
:ref:`call_graph_state_design`). It is replaced because the settings of a
nested driver had to be re-declared by every driver around it, the rules for
nested drivers lived where a user could not see them, mistakes were found
only when the driver ran, and modules had to be locked to be run.

One Graph Class
===============

One class with an unresolved and a resolved state would avoid a second class,
but merging and linking only make sense before resolving, and running only
after. Two classes make the misuse a compile error.

A CallGraph That Can Change Submodules
=======================================

If a ``CallGraph`` kept a reference to the ``ModuleManager``, it could bind any
module to a submodule after it was resolved. It would then depend on the
``ModuleManager`` for as long as it lives, and a change could bring in modules
that were never checked for readiness. Submodules are therefore changed
before resolving, and the modules that a driver's inputs can switch to are
merged when resolving.

Outermost Driver First
======================

Applying the outermost driver first, and letting it win by refusing later
requests, was the rule of the previous design. Applying the innermost first
gives the same winner, needs no refusals, and reads as the precedence rule:
later, outer, requests override earlier, inner, ones.

Copying Shared Nodes When Resolving
===================================

An earlier draft of this design kept a driver's settings below it by copying
nodes of the ``CallGraph`` when resolving: a node that a driver changed, and
that was also used outside the driver, got a second node for the driver.
That put nodes the user never made into the ``CallGraph``, gave one module
several addresses, and left open whether a branch that is not taken should be
copied too. Copying when the driver runs states the same behavior as one
rule, leaves the ``CallGraph`` as the user configured it, and makes skipping
copies an implementation detail.

Places Instead of Nodes
=======================

Addresses could name places, so that changing a shared node through one path
would copy it for that place. That would break sharing whenever a setting is
changed, and a bare name of a shared setting would always be ambiguous. An
explicit ``split`` keeps the choice with the user.

Paths From the Root Only
========================

Accepting only bare names and paths from the root would be simpler, but a
user would need to know the whole path to a module to set it. Suffixes are
matched against the active graph, which is small, so the extra rule is cheap.

Checking Addresses When Locked
==============================

The previous design resolved the user's requests when the driver was locked.
That lets settings be made in any order, but finds mistakes only when the
calculation runs. Checking each change when it is made finds them at once,
at the cost of making a branch's choice before setting what only matters for
that branch.

**********************
Further Considerations
**********************

- **Implementation.** A condition of a driver can only test the driver's own
  inputs so far. The plan is to let it test any setting of the ``CallGraph``
  next.
- **Recording a CallGraph.** A ``CallGraph`` holds every setting of a
  calculation with its source, so it is a natural record of provenance to save
  with the results.
- **Comparing CallGraphs.** Showing the settings in which two ``CallGraph``
  objects differ would help users understand why two calculations differ.
- **Caching resolved graphs.** ``Module::run_as`` resolves a new ``CallGraph``
  on each call from outside a run. If resolving proves costly, the
  ``ModuleManager`` could keep the last ``CallGraph`` of each module, and make
  a new one only after a module graph it depends on changed.
- **Lifetime of a CallGraph.** A ``CallGraph`` holds the ``ModuleManager``'s
  caches and fingerprint table, not the ``ModuleManager``. Since the table holds
  Python objects, a ``CallGraph`` should still not outlive the Python
  interpreter.
- **Deprecating locking of modules.** When to remove ``Module::lock`` and
  ``Module::unlocked_copy`` is left open.
- **History.** An earlier version of this page designed a ``CallGraph`` in
  which every module ran as a ``CallGraphNode`` that pointed to its module.
  That design was replaced by overlay modules, which are in turn replaced by
  this one. Unlike ``CallGraphNode``, a node of this design holds the settings
  of its module, and running materializes the nodes into ``Module`` objects,
  so modules run as before.
