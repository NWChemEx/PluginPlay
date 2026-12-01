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

.. _call_graph_state_design:

######################
State of a Call Graph
######################

This page lists the state that determines what running a module does, and
says which class holds each piece at runtime. The classes are designed in
:ref:`call_graph_class_design`.

***************************
What is Call Graph State?
***************************

Running a module runs the modules bound to its submodules, which run the
modules bound to theirs, and so on. The state of a call graph is everything
that decides what that run does:

- the *shape* of the graph, *i.e.*, which module is bound to each submodule;
- the *inputs* each module runs with; and
- the *bookkeeping* PluginPlay keeps for each module: whether it is locked,
  whether it memoizes, its cache, its timer, and its runtime.

As :ref:`call_graph_design` established, the nodes of the call graph are
modules, and its edges are the submodules that bind them.

******************************
Why Document Call Graph State?
******************************

Several parties set the state of a call graph: the developer of each module,
the plugins, the drivers, and the user. Each needs somewhere to put its
settings that does not overwrite the others, and a run needs one combined
state that can not change while it runs. This page sets out where each piece
lives, and why.

*************************
Call Graph State Concerns
*************************

#. **One owner per source.**

   - Each source of settings writes its own values, so setting one source can
     not change another, and who set a value is never lost.

#. **No copies of state.**

   - Inputs may be large, *e.g.*, a molecule or a basis set, so they are not
     copied to change one setting, to resolve a call graph, or to run one.

#. **Implementations are shared.**

   - A module's implementation is never copied or changed after it is made,
     so every module of a type shares it.

#. **The ModuleManager's modules are not changed by drivers or runs.**

   - Resolving, configuring, and running a call graph leave the
     ``ModuleManager``'s modules as they were.

#. **Sharing is preserved.**

   - A module bound in several places in a call graph is one node, so it
     runs, memoizes, and is timed as one module.

#. **State is immutable while it runs.**

   - A running call graph can not change, and neither can anything it reads.

#. **Memoization is correct.**

   - Two modules with the same memoization key compute the same results.

***********************
The Sources of Settings
***********************

The settings of a module come from five sources. Each is set by someone
different, and each later source overrides the earlier ones:

.. list-table::
   :header-rows: 1
   :widths: 20 18 32 30

   * - Source
     - Set by
     - How
     - Stored in
   * - 1. Developer
     - Module developer
     - ``add_input``, ``add_submodule``, ``set_default``, in the module's
       constructor
     - ``ModuleBase``
   * - 2. Plugin
     - Plugin developer
     - ``ModuleMap::change_input`` and ``change_submod`` in the plugin's
       constructor, and ``default_submod_from``
     - The module's ``ModuleGraph``
   * - 3. Driver
     - Driver developer
     - ``set_target`` and ``set_default`` on the driver's ``add_input`` and
       ``add_submodule``, ``when``, and ``wire_memoization``, in the driver's
       constructor
     - The developer's ``CallGraphRequest`` in ``DriverBase``, applied to the
       ``CallGraph`` when it is resolved
   * - 4. User, on a module
     - User
     - ``change_input``, ``change_submod``, and ``turn_off_memoization`` on
       the ``ModuleManager`` or a ``Module``
     - The module's ``ModuleGraph``
   * - 5. User, on a call graph
     - User
     - ``change_input``, ``turn_off_memoization``, and ``split`` on the
       ``CallGraph``
     - The ``CallGraph``

Within source 3, a driver's requests override those of the drivers nested
inside it, since drivers are applied innermost first. The user's sources come
last: a user's setting overrides any driver's. A driver request marked
``required()`` that a user overrides makes resolving, or locking, fail.

Sources 1 and 3 are written by developers and live in implementation classes,
``ModuleBase`` and ``DriverBase``, which never change after they are made.
Sources 2 and 4 are settings of the ``ModuleManager``'s modules and live in
their ``ModuleGraph`` objects. Source 5 is a setting of one calculation and
lives in its ``CallGraph``.

Each value is stored with its source, and values that are overridden are kept
(see :ref:`call_graph_class_design`). This is the "configurations stored as
differences" that :ref:`module_manager_design` asked for: what the user set
is stored apart from what the developer and the plugin set.

******************
Where State Lives
******************

The sources above are what people set. The state a run reads is the result of
combining them. It passes through three objects.

The ModuleManager's Modules
===========================

``ModuleBase`` holds the developer's declarations: the inputs with their
defaults, the submodules with their property types, the property types and
results, the description, and the citations. For a driver, ``DriverBase`` also
holds the developer's ``CallGraphRequest``. ``ModuleBase`` also holds the UUID
and the runtime the ``ModuleManager`` gives it, and the module's internal cache.
The ``ModuleManager`` keeps one ``ModuleBase`` per module type, and every module
of that type shares it through a ``std::shared_ptr``.

Each module of the ``ModuleManager`` has a ``ModuleGraph``, whose root node
holds the plugin's and the user's settings for the module, with their sources.
Its edges link to the ``ModuleGraph`` objects of the modules bound to its
submodules, so a module graph holds one module's settings, not copies of the
settings of the modules below it.

The ``Module`` a user gets from the ``ModuleManager`` is a handle: its
``ModulePIMPL`` holds a ``std::shared_ptr`` to the ``ModuleBase``, a
``std::shared_ptr`` to the ``ModuleGraph``, the pointer to its cache in the
``ModuleManager``'s caches, and its timer. It no longer copies the inputs and
submodule requests of the ``ModuleBase``.

The CallGraph
=============

Resolving a module merges its ``ModuleGraph`` with the graphs it links to into a
``CallGraph``, applies the drivers' requests, and checks that the result is
ready to run. A node of the ``CallGraph`` holds the settings of one module, from
sources 2 to 5, and reads source 1 from the ``ModuleBase``. Values are shared
between the ``ModuleGraph`` and the ``CallGraph`` until one of them sets a new
value, so nothing is copied by resolving. This follows the
`copy-on-write <https://nwchemex.github.io/author/idioms/copy_on_write/>`__
idiom, and is safe because a value is never changed in place.

- **Sharing.** Two edges that link to the same ``ModuleGraph`` lead to one node.
  A driver does not change the nodes below it: when it runs, it copies them
  and applies its requests to the copies, so a node used both below a driver
  and outside it is still one node.
- **Drivers.** A driver is a node like any other. Its requests become links
  from its inputs and submodules to their targets, and rules that pick a
  branch of each conditional chain. They change the nodes of the ``CallGraph``,
  never the ``ModuleGraph`` objects.
- **Unlocked.** A ``CallGraph`` is unlocked until it runs, so the user may
  configure it.

The Materialized Modules
========================

Locking a ``CallGraph`` makes one locked ``Module`` for each active node, and
for each copy a driver needs, a *materialized* module. Its ``ModulePIMPL``
holds the node's resolved inputs, with a copy's driver requests applied, and
the submodule requests bound to the materialized modules of the node's
children. It shares the node's ``ModuleBase`` and the cache of the module the
node came from. These are the modules a ``run_`` gets as its submodules, and
the modules that run.

Materialized modules are ordinary ``Module`` objects, so ``Module::run``,
``Module::run_as``, and a module's ``run_`` need no changes. They are locked,
and so is the ``CallGraph`` that made them, so nothing a run reads can change.

Bookkeeping
===========

.. list-table::
   :header-rows: 1
   :widths: 25 35 40

   * - State
     - Lives in
     - Notes
   * - Lock flag
     - The ``CallGraph``, and each materialized module
     - The ``ModuleManager``'s modules and their graphs are never locked.
   * - Memoization on/off
     - A setting of each node, with its source
     - A driver's memoization policy is applied to the ``CallGraph``'s nodes.
   * - Module cache
     - ``ModuleManager`` caches, pointed to by ``ModulePIMPL``
     - A materialized module shares the cache of the module its node came
       from.
   * - Memoization key
     - Computed by ``ModulePIMPL`` when run
     - Must include the state below the module, see `Memoization`_.
   * - Timer
     - ``ModulePIMPL``
     - Each materialized module has its own, so the ``CallGraph`` can report
       the time of each node.
   * - Internal cache, runtime, UUID
     - ``ModuleBase``
     - Shared by every module of the type.
   * - Inactive settings
     - The ``CallGraph``
     - Recorded when it is resolved, configured, and locked, and returned by
       ``CallGraph::inactive_settings()``.
   * - Fingerprint
     - ``ModulePIMPL`` of a materialized module
     - Computed when the ``CallGraph`` is locked, see `Memoization`_.

Memoization
===========

A memoization key used to be a module's inputs plus the UUIDs of its
submodules' implementations. Modules of the same type share a ``ModuleBase``,
and so a UUID, so two modules with different state below them could have the
same key. Materialized modules make this more common: the materialized modules
of two ``CallGraph`` objects share the caches of the ``ModuleManager``'s
modules, whatever settings their nodes have.

The key must instead identify the state of everything below the module. Each
materialized module gets a *fingerprint* when the ``CallGraph`` is locked,
computed from:

- the UUID of the module's implementation,
- the module's bound inputs,
- whether the module memoizes, and
- the fingerprints of the modules bound to its submodules, labeled by
  submodule key.

Two modules have the same fingerprint exactly when they and everything below
them would run with the same state. The memoization key of a call is the
merged inputs plus the fingerprints of the submodules. This removes the false
matches, and lets modules share results when they really are the same,
*e.g.*, a driver's copy of a module and the module itself when the driver's
requests leave its settings as they were, or the modules of the ``CallGraph``
of a second ``Module::run_as`` with the same settings.

The fingerprint must be cheap to compare and to store in many keys, so it is
an interned ID: a ``FingerprintTable`` maps the full description of a module,
*i.e.*, the four items above, to an ID. A fingerprint is a string, so the map
from submodule keys to fingerprints has the type the submodule UUIDs had, and
the cache and its databases are unchanged. Each ``ModuleManager`` owns a table,
and its ``CallGraph`` objects share it. A ``CallGraph`` resolved from a module
outside a ``ModuleManager`` uses a table of its own. The table must not outlive
the Python interpreter, since it holds Python objects among the inputs it has
seen. A table shared by the whole process was tried and crashed when it was
destroyed after the Python interpreter.

**********************************
Comparison With Overlay Modules
**********************************

The previous design kept layers 1 and 2, *i.e.*, the developer's and the
user's settings, in the modules: ``ModulePIMPL`` copied the inputs and
submodule requests of the ``ModuleBase``, and ``change_input`` changed the copy.
A driver's requests were resolved, when the driver was locked, into *overlay
modules*: ``Module`` objects that pointed to the original module and stored
only what the driver changed. The driver owned its overlays, and running it
locked the overlays and the originals.

Overlay modules and the nodes of a ``CallGraph`` hold the same thing, a module
plus the settings a driver changed. The differences are:

- **Provenance.** An overlay stored the driver's changes on top of a module
  whose own settings had no sources. A node stores every source.
- **Nested drivers.** Each driver resolved its own overlays, and a nested
  driver's overlays were made on top of the enclosing driver's, with rules for
  which driver wins. A ``CallGraph`` applies every driver's requests to one set
  of nodes, innermost first, so the rules are the precedence rule.
- **One place to configure.** The settings of an overlay could only be
  reached through the driver that made it. A ``CallGraph`` lists every free
  setting in it.
- **Locking.** Running a driver locked the ``ModuleManager``'s modules below
  it. Running a ``CallGraph`` locks only the ``CallGraph`` and its materialized
  modules.
- **Inputs by reference.** An overlay referred to the original's input values
  with ``AnyField::cref_clone``, which was only safe while the original was
  locked, and had to be rebuilt when the original changed before the driver
  was locked. The nodes share immutable values instead, so they can not
  dangle.

An earlier design still, :ref:`call_graph_class_design` before it was cut
back, made the call graph explicit with a ``CallGraphNode`` for every module,
and ran modules as nodes. Its nodes did not hold settings, and running needed a
``Module::run`` overload for nodes. Materialized modules keep a module's
``run_`` unchanged.

**********************
Further Considerations
**********************

- **Implementation.** None of this is implemented. The code still copies the
  settings into ``ModulePIMPL`` and resolves drivers into overlay modules.
- **Copies in the fingerprint table.** The ``FingerprintTable`` copies the
  inputs of each description it stores. Since the values of a ``CallGraph`` are
  shared and immutable, it could share them instead.
- **Python.** Materialized modules are ``Module`` objects, so the Python
  bindings of ``Module`` cover them. ``ModuleGraph`` and ``CallGraph`` need
  bindings of their own.
