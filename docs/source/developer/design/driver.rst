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

.. _driver_design:

#################
Designing Drivers
#################

This page describes the design of drivers. A driver is a module that
configures the call graph below it. It replaces the convention that a "driver
module" is simply a module whose ``run_`` mostly calls submodules.

.. note::

   This page describes drivers in terms of the ``ModuleGraph`` and
   ``CallGraph`` classes of :ref:`call_graph_class_design`, which are
   implemented. The previous implementation resolved drivers into overlay
   modules,
   which is described under `Overlay Modules`_.

*****************
What is a Driver?
*****************

Drivers are modules that configure the entire call graph below them. They need
the ability to set inputs/submodules non-locally. Drivers are essential for
hiding the complexity of a call graph from the user, and for allowing multiple
configurations of the same call graph to easily be used in the same session.

***********************
Why Do We Need Drivers?
***********************

.. _fig_switching_modules:

.. figure:: assets/switching_modules.png
   :align: center

   Left the original graph. Right the graph resulting from using module "E"
   instead of "D". The question is how can both graphs be loaded into the
   ``ModuleManager`` simultaneously?

Consider the two graphs shown in :numref:`fig_switching_modules`. Let's call
the left graph "L" and the right graph "R". If we choose to have graph "L" be
the default graph that is loaded into the ``ModuleManager`` the user can go
from  graph "L" to graph "R" by telling the ``ModuleManager`` to switch the
submodule node "C" uses from node "D" to node "E". While viable, this is not
necessarily user-friendly as running "R" vs "L" means the user needs to know to
switch "D" to "E".

If we wanted to make it easy to run both "R" and "L" one option is to make
copies of the "A" and "C" modules. Let "RA" and "RC" respectively be those
copies. Then it becomes possible to have both the "L" and "R" graphs loaded into
the ``ModuleManager`` by default. More specifically, the original "A" module
still encodes the "L" call graph and nothing changes. To encode the "R" graph
we wire "RC" to call "E" and "RA" to call "B" and "RC". Users executing "RA"
then get the "R" call graph. While this solution works, it can be tedious
depending on how nested the graph is. It also can be wasteful because the two
graphs may have a substantial amount of overlap.

In summary: drivers are needed to automate this process. We want a user to be
able to tell the driver "I want configuration L" or "I want configuration R"
and have the driver handle the wiring details.

A Motivating Example
====================

The initial implementations of QCUP-SCF ran the same SCF loop as an ordinary
SCF calculation, but it:

- asked the integral modules for uncertain values instead of ``double`` values,
- replaced the four-center ERIs with an ERI module that attaches an error
  model,
- picked one of several error models, each with its own inputs, and
- attaches uncertainty to the converged orbitals and energy.

This took about twenty ``change_input`` and ``change_submod`` calls on
modules across four plugins. These calls lived in an application, not in any
plugin. This approach has several problems:

#. There was no single place to look. A user who wanted to change the error
   model had to know which module, several levels below the SCF driver, held
   the choice.
#. The settings were not first-class. They were arguments of a helper function,
   so PluginPlay could not list them, document them, or record them.
#. The wiring changed the ``ModuleManager``'s modules in place. An ordinary
   SCF and a QCUP-SCF could not be used in the same session, and neither
   could two QCUP-SCFs with different error models, *e.g.*, for a dimer and its
   monomers.
#. Every application that wanted QCUP-SCF had to repeat the wiring.

This was the switching problem from :numref:`fig_switching_modules`, at scale.

***************************************
How Does a Driver Differ From a Module?
***************************************

Drivers are a type of module. So they have all the properties of a module. Both
drivers and modules can be thought of as the root of a call graph. The key
difference is that a driver can set inputs and submodules for all modules in
its call graph, while a module can only manage its own inputs and submodules.

.. note::

   In practice, there's nothing stopping a module from making a copy of its
   call graph, changing inputs/submodules of the copies, and then running the
   copies. By using a driver, you don't have to manage this machinery
   yourself, and nothing has to be copied.

To facilitate setting non-local inputs/submodules, a driver has a
``CallGraphRequest``: a list of *wiring requests*, each naming an input or
submodule of a module below the driver and the value it should have. When a
module whose call graph contains the driver is resolved into a ``CallGraph``,
the requests are applied to the nodes of the ``CallGraph`` (see
:ref:`call_graph_class_design`). The ``ModuleManager``'s modules are not
changed.

*********************
Driver Considerations
*********************

#. Drivers target a plugin, or series of plugins. They are not meant to be
   fully general.

   - This means drivers will have some idea of what modules can be below them
     and what other modules are available to them.
   - This also means that drivers will assume a certain modularity of the call
     graph. For example, a driver may assume that two steps are always done
     as two separate modules, whereas some modules may combine the steps into
     one module.
   - A driver can live in a plugin that does not load the other plugins it
     targets. The modules it needs from them are defaults from preferred
     providers, so the driver works with whichever providers are loaded (see
     `Drivers and Plugins`_).

#. Drivers are modules

   - There is one concept, not two. A driver is written, configured, run,
     memoized, and used as a submodule like any other module.
   - The one exception: a driver's requests name modules by key, so they are
     resolved with the help of the ``ModuleManager`` that holds the driver.
     A driver outside a ``ModuleManager`` can only be run if every module its
     requests name is already in its call graph.
   - Users do not learn a new API for drivers. A driver's settings are its
     inputs and submodules, which are settings of the ``CallGraph`` like
     those of any other module.
   - Existing modules are unaffected unless they opt in by deriving from
     ``DriverBase``.
   - Whether a module is a driver follows from its type, not from what its
     constructor happens to call. Module and driver developers choose
     consciously, since PluginPlay treats the two differently, *e.g.*, when it
     locks them.

#. Every setting is exposed

   - Every setting a driver makes is an input or submodule of the driver,
     forwarded to the inputs/submodules of the modules below it. The driver's
     author picks the default, and the user can change it.
   - A driver never sets a value the user can not see or change. Fixed values
     appear only in conditional wiring, where a setting the user can change
     chooses between them.

#. One place for the user

   - Users see a driver's settings as settings of the ``CallGraph``, and don't
     need to know where these settings are used.
   - The settings of a nested driver are settings of the same ``CallGraph``,
     so an enclosing driver does not need to declare them again.

#. Settings are targeted.

   - Each forwarded setting (input or submodule) names the module(s) and
     input/submodule it affects.
   - There is no "settings object" that modules are expected to read. The driver
     changes a targeted submodule's inputs/submodules directly, so that module
     cannot silently ignore the changes.

#. Settings may stop applying

   - The user can change the call graph in ways the driver did not anticipate,
     *e.g.*, by swapping a submodule. This may cause a module to be removed
     from the call graph, meaning the setting has nothing to change.
   - Such a setting is "inactive."" It is skipped and reported, not treated as
     an error, since the user's change made it irrelevant.
   - A setting whose target is not known to the ``ModuleManager`` at all is an
     error, since it is almost certainly a typo.
   - A driver author can mark a setting that must take effect as required.

#. Settings can choose submodules

   - Some settings choose an algorithm, *e.g.*, which error model to use.
     These are submodules of the driver, forwarded to the module that uses
     them. Because they are submodules, the choice is checked against a
     property type.

#. Drivers do not change the ModuleManager's modules

   - A driver's settings are applied to the nodes of a ``CallGraph``. The
     ``ModuleManager``'s modules, and their ``ModuleGraph`` objects, are not
     changed, and those modules can still be used directly.
   - Two ``CallGraph`` objects of the same driver with different settings can
     be used side by side.
   - Running a ``CallGraph`` locks the ``CallGraph``, not the modules.

#. The call graph preserves sharing

   - A module that is used in more than one place below a driver is one node.
   - Any number of drivers can share a module. A driver's changes stay below
     it: when it runs, it copies the modules below it and applies its
     requests to the copies.

#. Wiring is applied when resolving

   - A driver's requests are applied when the ``CallGraph`` is resolved. A
     conditional chain picks its branch again whenever the user changes the
     input it tests.
   - To use other settings after a ``CallGraph`` has run, the user configures
     an unlocked copy of it.

#. Wiring may be conditional

   - One input of the driver may choose between several sets of values, *e.g.*,
     turning a feature on may change several modules at once.

#. Drivers compose

   - A driver can be used inside another driver. The enclosing driver
     configures the nested driver through the nested driver's inputs and
     submodules, or the modules below it directly. For example, an
     uncertainty-quantified SCF driver wraps an ordinary SCF driver, which
     chooses the Fock operator, and sets the integrals the SCF driver's
     modules use.
   - Settings of the nested driver that the enclosing driver does not set are
     still settings of the ``CallGraph``, so the user can set them directly.

#. Python

   - Modules written in Python must be able to be drivers.

***********************
Alternatives Considered
***********************

Before the current design doc, driver modules were a consideration of the
module design doc. This is the origin of "Design 1.0" and "Design 2.0" below.
Realizing that neither Design 1.0 or Design 2.0 solved the problem, the other
alternatives in this section were considered.

Design 1.0
==========

To ensure that driver modules interoperate with other modules, driver modules
also inherit from ``ModuleBase``. We want the
``run`` member of the driver module to have minimal branching, thus logic for
swapping modules should happen before ``run`` is called. Our solution is to
introduce ``ModuleBase::pre_run``. This method allows the derived module to
manipulate the input values and submodules ``run`` will call before they are
passed to ``run``. By default ``ModuleBase::pre_run`` will just return the
inputs and submodules provided to it. To define a driver module, the module
developer overrides the default implementation. For symmetry we also introduce
``ModuleBase::post_run`` which allows the derived class to manipulate the
results before they are given back to the caller of ``Module::run``.

The official C++ API for declaring a module is to use the ``DECLARE_MODULE``
macro. If the user is going to override ``pre_run`` or ``post_run`` this changes
the declaration needed (i.e., the signature for ``pre_run`` and/or ``post_run``
must be part of the declaration). To avoid an API break we introduce a new macro
``DECLARE_MODULE_DRIVER``, for symmetry we require users to override both
``pre_run`` and ``post_run`` if they choose to write a driver (even if they
only need one or the other).

Design 2.0
==========

.. note::

   This is here for historic context, it's NOT current.

In prototyping design 1.0, it was realized that ``Module::run`` looks like:

.. code-block:: c++

   std::tie(inputs, submods) = module.pre_run(inputs, submods);
   auto rv = module.run(inputs, submods);
   rv = module.post_run(inputs, submods, rv);

With nothing between ``pre_run`` and ``run`` (or ``run`` and ``post_run``) there
is no reason (aside from partitioning preference) why the module developer can't
just put their pre-run and post-run logic inside their module's run overload.
More specifically the same inputs and submods that would go to ``pre_run`` can
just be fed to ``run``, then the same logic which would have happened in
``pre_run`` can just happen in ``run``. Similarly all information which would
have been fed into ``post_run`` is also available in ``run``.

Ultimately, it was thus realized that pre- and post- conditions can be handled
as is. Neither design 1.0 or 2.0 solved the driver problem:

- **Design 1.0** added ``pre_run`` and ``post_run`` hooks to ``ModuleBase`` so
  that a driver module could change its inputs and submodules before running.
- **Design 2.0** observed that anything ``pre_run`` and ``post_run`` can do,
  ``run_`` can do, and dropped the hooks.

Design 2.0 is correct about pre- and post-conditions, but it left the switching
problem to the author of each module. A module that wants to run a
different graph has to copy and rewire its submodules inside ``run_`` on every
call. Since ``unlocked_copy`` copies one module and shares its submodules
(``ModulePIMPL``'s copy constructor copies the ``shared_ptr`` to each
submodule), rewiring a module three levels down means copying every module on
the path by hand. This tightly couples the module to the graph below it, and
requires a significant amount of boilerplate code to appear in each driver.

A separate recipe class
=======================

A ``ModuleRecipe`` class, separate from ``ModuleBase``, would name a root
module, hold fixed wiring and typed options, and produce a configured copy of
the root module's call graph on first use.

- This solves the problem, but adds a second concept next to modules, with
  its own API (``add_recipe``, ``recipe``, ``copy_recipe``,
  ``change_option``) and its own Python ownership rules.
- Options would be a parallel system to module inputs, with their own type
  checking, memoization, and provenance.
- It leaves "driver module" as an unsupported naming convention, so the term
  "driver" stays ambiguous.

Hierarchical sub-drivers
========================

Every module in the call graph declares the settings of every module below it
as its own inputs, and forwards them inside ``run_``:

.. code-block:: c++

   MODULE_RUN(SCFLoop) {
       // Submodules are locked and shared, so they must be copied first
       auto f_mod = submods.at("Fock matrix builder").value().unlocked_copy();
       f_mod.change_input("UQ Type", inputs.at("UQ Type").value<std::string>());
       // ... and the Fock builder repeats this for the J and K builders
   }

- Modules that do not care about a setting, *e.g.*, the Fock matrix builder,
  gain inputs for it.
- Adding a setting changes the inputs of every module above the one that uses
  it.
- Every module on the path copies its submodules on every call, and two
  parents can set conflicting values on a shared module.

A variant asks each submodule for its settings at runtime. This avoids
listing the settings at compile time, but has the same remaining problems.

A shared settings module
========================

This generalizes the ``UQ Initializer`` module from Integrals. Every module
that needs a setting takes a ``"Settings"`` submodule, and every such
submodule is bound to the same module, so one ``change_input`` reaches all of
them.

- This works well when the shared module does one thing. ``UQ Initializer``
  only answers "how do I make an uncertain value?".
- A general settings module is a contract that is not enforced. A new setting
  may not be read by the modules it is meant for, and two settings may
  conflict. Nothing reports either problem.

Promoted inputs
===============

Similar to promoted variables in OpenMDAO, the ``ModuleManager`` would link
one input of a module to inputs of other modules:

.. code-block:: c++

   mm.promote_input("My driver", "Tolerance",
                    {{"My step", "Tolerance"}, {"A helper", "Tolerance"}});

- This changes the ``ModuleManager``'s modules in place, so it has the third
  problem from `A Motivating Example`_.

Wired inputs are promoted inputs whose targets are nodes of a ``CallGraph``
rather than the ``ModuleManager``'s modules. Applying them to a ``CallGraph``
removes the reason promoted inputs were rejected.

A wiring function
=================

Each application, or one shared package, provides a function such as
``configure_qcup(mm, uq_type, error_model)``.

- This is how QCUP-SCF was first implemented. The settings were not first-
  class, and the ``ModuleManager``'s modules were changed in place (see
  `A Motivating Example`_).

Overlay Modules
===============

The previous version of this design resolved a driver's requests when the
driver was locked, into *overlay modules*: ``Module`` objects that pointed to
the ``ModuleManager``'s modules and stored only what the driver changed. The
driver owned its overlays. That design was implemented before the
``CallGraph``, and :ref:`call_graph_state_design` compares the two. It was
replaced because:

- the user configured a driver through its inputs and submodules, so every
  setting of a nested driver that a user might want had to be declared again,
  and forwarded, by every driver around it, *e.g.*, the QCUP SCF driver's
  ``"DFT Functional"``;
- letting an enclosing driver set modules below a nested driver needed rules
  for reaching through nested drivers and for which driver wins, applied
  inside each driver's resolution;
- the user's requests and typos were checked only when the driver ran; and
- running a driver locked the ``ModuleManager``'s modules below it.

***************
Driver Strategy
***************

The design adds two classes:

- ``CallGraphRequest``, an ordered list of wiring requests: what to set on the
  modules below a driver.
- ``DriverBase``, derived from ``ModuleBase``, which holds the driver
  developer's ``CallGraphRequest`` and the functions that fill it.

There is no ``Driver`` class derived from ``Module``, and no ``DriverPIMPL``.
A user configures a driver's settings like any other module's, through the
``ModuleManager`` or the ``CallGraph``. When a module whose call graph contains
the driver is resolved, the driver's requests are applied to the
``CallGraph`` (see `Resolving a Driver`_).

The CallGraphRequest Class
==========================

``CallGraphRequest`` would be declared in
``pluginplay/call_graph/call_graph_request.hpp``. It is data: it names its
targets by key and resolves nothing itself. A sketch:

.. code-block:: c++

   class CallGraphRequest {
   public:
       // Read-only views, in the order the requests were made
       const request_list_type& requests() const noexcept;
       const chain_list_type& conditional_wiring() const noexcept;
       bool empty() const noexcept;

   private:
       // Only DriverBase, DriverInput, and DriverSubmodule may call these
       friend class DriverBase;
       friend class DriverInput;
       friend class DriverSubmodule;

       // Pass the value of the driver's input/submodule on to a target
       WiringRequest& forward_input(type::key module_key,
                                    type::key target_input_key,
                                    type::key input_key);
       WiringRequest& forward_submod(type::key module_key,
                                     type::key target_callback_key,
                                     type::key callback_key);

       // Conditional wiring and memoization
       template<typename T>
       ConditionalWiring& when(address_type setting, T value);
       void wire_memoization(bool on, std::vector<type::key> except = {});
   };

The public functions are read-only, so that PluginPlay and users can inspect
a driver's requests. The private ones are reached only through
``DriverBase``, *i.e.*, from a driver's constructor: forwarding through
``set_target`` (see `Declaring a Driver`_), chains through ``when`` (see
`Conditional Wiring`_), and the memoization policy through
``wire_memoization``. Fixed values are set only in the branches of a chain.

A ``WiringRequest`` names one target, *i.e.*, an input or submodule of a module
below the driver, and what it should be set to. Every target is strictly below
the driver. A driver's own inputs and submodules are set the usual way, by its
developer's declarations and the user's ``change_input`` and
``change_submod``.

A driver has one request, the developer's, held by ``DriverBase`` and filled
in the driver's constructor. Users do not add requests. They change the
settings of the ``CallGraph`` instead, and their settings override the
driver's (see `Overriding a Driver's Choices`_).

The DriverBase Class
====================

``DriverBase`` would be declared in ``pluginplay/driver/driver_base.hpp``.
``ModuleBase`` gets a virtual ``call_graph_request()``, which returns an empty
``CallGraphRequest``. ``DriverBase`` overrides it to return the request its
constructor filled. Putting the request in a class of its own, rather than in
``ModuleBase``:

- makes being a driver a property of the type, so module authors and
  PluginPlay can tell drivers from other modules;
- guarantees that modules which do not derive from ``DriverBase`` keep
  today's behavior; and
- keeps ``ModuleBase``, which every module derives from, almost unchanged.

A sketch of the class:

.. code-block:: c++

   class DriverBase : public ModuleBase {
   public:
       // The developer's request, which the constructor filled
       const CallGraphRequest& call_graph_request() const override;

   protected:
       template<typename DerivedType>
       explicit DriverBase(DerivedType* self) : ModuleBase(self) {}

       // Called from the derived class's constructor. These hide the
       // ModuleBase functions of the same name, and return wrappers that can
       // also wire the new input/submodule to targets.
       template<typename T>
       DriverInput add_input(const type::key& key);
       template<typename PropertyType>
       DriverSubmodule add_submodule(const type::key& key);

       // Conditional wiring and memoization
       template<typename T>
       ConditionalWiring& when(address_type setting, T value);
       void wire_memoization(bool on, std::vector<type::key> except = {});

   private:
       // The developer's request
       CallGraphRequest m_request_;
   };

The constructor takes the derived object, as ``ModuleBase``'s does, so that
``ModuleBase`` can still record the derived type. ``Module::is_driver()`` is
true exactly when the implementation derives from ``DriverBase``.

The module macros have driver versions, so a driver is declared the same way a
module is:

- ``DECLARE_DRIVER(driver_name)`` declares a class ``driver_name`` that derives
  from ``DriverBase``.
- ``DRIVER_CTOR(driver_name)`` starts the definition of its constructor.
- ``DRIVER_RUN(driver_name)`` starts the definition of its ``run_``. Since
  ``run_`` has the same signature for drivers and modules, it is an alias of
  ``MODULE_RUN``, provided for symmetry.

The DriverInput and DriverSubmodule Classes
-------------------------------------------

``ModuleBase::add_input`` returns the new ``ModuleInput``, so that its
setters can be chained, *e.g.*, ``add_input<double>("Tol").set_default(1.0)``.
``DriverBase::add_input`` returns a ``DriverInput`` instead: a thin wrapper
that holds a reference to the new ``ModuleInput`` and to the driver's request.
It has the chainable setters of ``ModuleInput``, *e.g.*, ``set_default``,
``set_description``, ``add_check``, and ``make_optional``, each of which calls
the ``ModuleInput``'s setter and returns the wrapper. It adds:

- ``set_target(module_key, target_input_key)``, which requests that the value
  of this input of the driver is also set as the input ``target_input_key`` of
  the module ``module_key`` below the driver; and
- ``set_required_target(module_key, target_input_key)``, which does the same
  and marks the request as required (see `Missing Targets`_).

``DriverSubmodule`` does the same for ``SubmoduleRequest``, which
``DriverBase::add_submodule`` returns, with ``set_description``,
``set_target``, and ``set_required_target``. It also adds
``set_default(submod_key)``, which names the module bound to the submodule if
the user binds none (see `Declaring a Driver`_).

The wrappers only forward and record, so they hold no state of their own and
can be discarded once the chain ends.

Declaring a Driver
==================

A driver's constructor declares its own inputs and submodules with
``add_input`` and ``add_submodule``, as a module's does, and wires each of them
to the modules below the driver with ``set_target``:

.. code-block:: c++

   DRIVER_CTOR(MyDriver) {
       satisfies_property_type<MyPT>();

       add_input<double>("Tolerance")
         .set_description("Convergence threshold of the step")
         .set_default(1.0e-8)
         .set_target("My step", "Tolerance")
         .set_target("A helper", "Tolerance");

       add_submodule<HelperPT>("Helper")
         .set_default("A helper")
         .set_required_target("My step", "Helper");
   }

- **Every setting is a driver input or submodule.** There is no way to wire a
  fixed value at the top level of the constructor, so every value the driver
  passes down is one the user can see and change. Fixed values appear only in
  conditional chains (see `Conditional Wiring`_).
- **Several targets.** ``set_target`` may be called several times on one input
  or submodule, once per target.
- **Other declarations.** ``when(setting, value)`` starts a conditional
  chain, and ``wire_memoization(on, except)`` requests whether the modules
  below the driver memoize, except for the modules whose keys are in
  ``except``.

A driver's submodule can not be bound in its constructor, since modules are
found by key. The default named with ``DriverSubmodule::set_default`` is
therefore recorded in the request, and resolving uses it if the submodule is
still unbound. The user changes it with ``change_submod`` on the
``ModuleManager``, as for any submodule. The default should be a module of the
driver's own plugin (see `Drivers and Plugins`_).

Module keys may be qualified keys, as for ``ModuleManager::at``, *e.g.*,
``{"integrals", "ERI4"}``.

A wired input must not be an input of a property type the driver satisfies.
Property-type inputs are passed on every call, but the requests, and so the
wired value, are applied to the ``CallGraph`` before the first call.
Property-type inputs are added by ``satisfies_property_type``, not by
``add_input``, so they have no ``set_target``. Wired inputs are set with
``change_input``, on the ``ModuleManager`` or on the ``CallGraph``, before the
``CallGraph`` runs.

A wired input or submodule is still an ordinary input or submodule of the
driver, and the driver's ``run_`` may use it too.

Overriding a Driver's Choices
=============================

Most of a driver's choices are its inputs and submodules, which the user
changes with ``change_input`` and ``change_submod``. For the rest, *e.g.*, a
choice the driver does not expose, the user sets the target directly:

.. code-block:: c++

   // A submodule, before resolving
   mm.change_submod("Module A", "Submodule", "My module");

   // An input, before or after resolving
   auto cg = mm.resolve("My driver");
   cg.change_input("Module A/Tolerance", 1.0e-10);

A user's setting always wins over a driver's, whether it is made on the
``ModuleManager``'s module or on the ``CallGraph`` (see
:ref:`call_graph_state_design`). A setting the driver links to its own input
or submodule is a *linked* setting of the ``CallGraph``. Setting it breaks the
link, and ``CallGraph::inactive_settings()`` reports that the user overrode
the driver. If the driver marked the request ``required()``, resolving, or
locking, fails instead, and names both.

Conditional Wiring
==================

Some settings change several things at once. ``set_target`` can not express
this, since it passes a value through unchanged. Other settings only matter
for one choice, *e.g.*, a threshold that only a screened method reads.

``when(setting, value)`` starts a *chain* of branches. Its condition holds if
the setting, *e.g.*, an input of the driver, has the value (see `What a
Condition Tests`_). ``otherwise(setting, value)`` starts a further branch with
its own condition, and ``otherwise()`` starts a final branch that applies if
no condition holds. A branch holds:

- fixed values, set with ``set_input(module_key, input_key, value)`` and
  ``set_submod(module_key, callback_key, submod_key)``; and
- forwarded inputs and submodules of the driver, with
  ``forward_input(module_key, target_input_key, input_key)`` and
  ``forward_submod(module_key, target_callback_key, callback_key)``. These
  work like ``set_target``, but only when the branch is taken.

The two kinds take the same arguments, except that a forward ends with the key
of the driver's input or submodule where a fixed value ends with the value.
For example:

.. code-block:: c++

   add_input<bool>("Enable feature").set_default(false);
   add_input<double>("Feature tolerance").set_default(1.0e-6);

   when("Enable feature", true)
       .set_submod("Module A", "Submodule", "Feature module")
       .forward_input("Feature module", "Tolerance", "Feature tolerance")
       .otherwise()
       .set_submod("Module A", "Submodule", "Plain module");

"Feature tolerance" only matters when "Enable feature" is true, so it is
forwarded in that branch rather than with ``set_target``.

- **First match.** The conditions are tested, when the ``CallGraph`` is
  resolved and whenever a setting they test changes, in the order the
  branches were declared. Only the first branch whose condition
  holds is applied. If none holds and there is no ``otherwise()``, nothing in
  the chain is applied.
- **One owner per target.** Within the developer's request, a target is set by
  at most one thing: one ``set_target``, or one chain. The branches of a chain
  may all set or forward to the same target, which is the point of a chain.
  Breaking this rule throws, so a driver's own settings never compete and need
  no precedence rule. The rule is checked on the keys in the driver's
  constructor, and again on the nodes when the requests are applied, which
  catches two keys for the same module, *e.g.*, ``"X"`` and
  ``{"plugin", "X"}``. The user's settings are exempt, since overriding the
  developer's is their purpose.
- **Readable.** Everything one input changes is written in one place, so a
  reader, and PluginPlay, can answer "what does the input change?"
  ``CallGraphRequest::conditional_wiring()`` lists each chain with its
  branches and their conditions.
- **Settings of branches not taken.** An input or submodule of the driver that
  is only forwarded in branches that are not taken has no effect. If the user
  changed it, *i.e.*, its value differs from the default its developer gave
  it, this is reported as an inactive setting, *e.g.*, ``"My driver":
  "Feature tolerance" has no effect because no branch that forwards it was
  taken``. If it has its default value, nothing is reported, since the user
  did not ask for anything that was ignored. An input or submodule that is
  also used by ``set_target`` is never reported this way.
- **Same rules as other settings.** Inactive wiring requests in the branch that
  is taken are reported like any other (see `Missing Targets`_), and
  ``required()`` on a branch marks every wiring request in it as required.
  Requests in branches that are not taken are not checked. The user's
  settings win over the chains, so users can still override them.

Because a chain is data rather than code, it is exported to Python as is,
*e.g.*, ``self.when("Density fitting", True).set_submod(...)``, and it can be
recorded with the driver's results. It also tells a reader, and PluginPlay,
which settings matter for which choice.

What a Condition Tests
----------------------

A driver reconfigures the ``CallGraph`` below it, so a condition may test any
setting of that ``CallGraph`` the driver can see, not only the driver's own
inputs. In particular, an enclosing driver can test an input of a driver
nested in it, and need not declare and forward the input only to test it (see
`Nested Drivers`_). For example:

.. code-block:: c++

   add_submodule<simde::AOEnergy>("SCF").set_default("SCF Driver");

   when({"SCF", "DFT Functional"}, "SVWN3")
       .set_submod("XC error", "Grid", "SVWN3 reference grid")
       .otherwise()
       .set_submod("XC error", "Grid", "Default reference grid");

The rules are:

- **Addresses start at the driver.** A condition's address is anchored at the
  driver: a single key names an input of the driver, and a longer address
  starts with the key of one of the driver's submodules, *e.g.*,
  ``{"SCF", "DFT Functional"}``. Suffixes are not used, so what a condition
  tests can not change with what the user binds elsewhere in the graph.
- **A condition sees the CallGraph as the driver runs.** The value tested is
  the setting's value when the driver runs, *i.e.*, the value set by the
  developer, a plugin, the user, or an enclosing driver, which runs first
  (see `Resolving a Driver`_). A driver nested in this one has not run yet,
  so its changes are not seen.
- **No settings the driver or a nested driver sets.** A condition must not
  test a setting that the driver's own requests set, or that a driver nested
  in it sets with ``set_target`` or in any branch of a chain. The condition
  would see the value from before that driver runs, not the value the module
  runs with. Resolving throws, and the message names the nested driver's input
  to test instead. Since the check uses every branch, not only the branch
  taken, it does not depend on the other settings.
- **No property-type inputs.** A condition must not test an input of a
  property type, of the driver or of any module below it, for the same reason
  as wired inputs. This also keeps a driver's branch fixed while the
  ``CallGraph`` runs.
- **Missing settings.** If the address can not be followed, *e.g.*, because
  the user bound a module without the input to the submodule it starts with,
  the condition does not hold, and this is reported as an inactive setting.
  The keys after the first name settings of whatever modules are bound, so a
  misspelled key can not be told from a module without the setting, and is
  reported the same way rather than being an error. The first key names an
  input or submodule of the driver itself, so it is checked when the driver
  is constructed, and a misspelled first key is an error.

Letting a condition also see the changes of nested drivers was considered.
It would let an enclosing driver react to a choice a nested driver made, but
the enclosing driver's requests may change the nested driver's inputs, and
so its choice, and so what the enclosing driver tested. Resolving would then
need to find a fixed point. Testing the CallGraph as the driver runs avoids
the cycle, and matches the order in which drivers run.

Complicated Choices
-------------------

A condition tests one setting against one value. A choice that depends on
several settings, or that needs other logic, belongs in a driver of its own:

- If the affected modules share a parent that can be swapped, write a driver
  for each configuration of that parent. The outer driver wires a submodule
  for the parent, and the user picks which driver fills it. Each configuration
  is then type-checked by its property type, and the rules for nested drivers
  apply.
- Otherwise, write a driver whose ``run_`` dispatches between submodules, one
  per configuration, based on its inputs.

To enable arbitrary logic we would need to support lambdas, which are opaque
to PluginPlay. Turning the logic into a driver makes it visible so that it can
be read, tested, and reused by PluginPlay.

Resolving a Driver
==================

A driver's requests are applied when a module whose call graph contains the
driver is resolved, *e.g.*, with ``mm.resolve("My driver")`` (see
:ref:`call_graph_class_design`):

#. **Merge.** The ``ModuleGraph`` of the module being resolved, and the graphs
   it links to, are merged into the nodes of a ``CallGraph``. For each driver,
   the modules its requests name by key are merged too: the defaults of its
   submodules, and the modules of ``set_submod`` requests in every branch of
   every chain, taken or not. Finding a module by key is done through the
   ``ModuleManager`` that holds the driver, so a driver does not need a way
   to find modules itself.
#. **Bind defaults.** Each submodule of a driver that has a default from
   ``DriverSubmodule::set_default``, and that is still unbound, is bound to
   its default, with the driver source.
#. **Pick the branches**, **outermost driver first**. A driver's chains are
   tested once every driver around it has picked its branches, so the values
   those drivers set are known, as they are when the drivers run (see `What a
   Condition Tests`_). A condition never tests what a nested driver sets, so
   a nested driver's choice can not change an enclosing driver's, and one
   pass is enough.
#. **Apply the requests** of each driver to the nodes in its *region*, *i.e.*,
   the nodes reachable from it, nested drivers and the nodes below them
   included. Drivers are applied **innermost first**, so that an enclosing
   driver's request wins over a nested driver's for the same target (see
   `Nested Drivers`_). For each driver, in this order:

   #. its ``set_target`` requests, and the requests of the branch each of its
      chains picked, in the order they were declared. These never set the
      same target, so their order does not matter; and
   #. its memoization policy.

   Within the first, the requests that set submodules are applied before the
   requests that set inputs, since they decide which nodes are in the region.
   A request whose target a later request removes from the region is reported
   as inactive.

   A request is a link, not a copy: the target's value is the value of the
   driver's input or submodule, with the driver source, and follows it when
   the user changes it. The requests are recorded on the ``CallGraph``, but
   the nodes are not changed: when the driver runs, it copies the modules
   below it and applies its requests to the copies, so a module that is also
   used outside the driver is not changed there (see
   :ref:`call_graph_class_design`).
#. **Check** that the ``CallGraph`` is ready to run. Targets that are missing
   are handled as described in `Missing Targets`_.

When the ``CallGraph`` runs, it is locked, and each node, and each copy a
driver needs, is materialized into a locked ``Module``. The driver's ``run_``
gets the materialized modules as its submodules, so the changes are seen at
every level below the driver, and the modules run through the usual
``Module::run``.

Missing Targets
---------------

Consider a driver written with the left graph of
:numref:`fig_switching_modules` in mind, which sets inputs of module "D".
Before resolving the driver, the user swaps module "C" for a module "F" that
does not call "D". When the driver is resolved, "D" is not in its region, and
the settings that target "D" have nothing to change.

Making this an error would forbid the very changes drivers are meant to
support. Ignoring it silently would hide typos and modules that a newer version
of a plugin renamed. Resolving therefore tells the cases apart:

#. **The key is unknown.** The ``ModuleManager`` has no module with the
   target's key. This is an error. The message names the driver, the wiring
   request, and the key. The exception is a qualified key whose plugin is not
   loaded, which is treated as the next case (see `Drivers and Plugins`_).
#. **The module exists but is not in the region.** This includes a module that
   an earlier setting cut off from the driver, *e.g.*, by rebinding the
   submodule that called it. The setting is inactive and is skipped. It is
   recorded, *e.g.*, ``"My configurable driver": "Tolerance" has no effect
   because "A helper" is not in the call graph``. A target field that does
   not exist on a module that is in the region, *e.g.*, a misspelled input
   key, is an error.
#. **The setting belongs to a branch that is not taken.** The requests of the
   branch are not checked at all. The driver's inputs and submodules that only
   that branch forwards are reported as inactive only if the user changed them
   (see `Conditional Wiring`_).

A setting that only matters for one choice of submodule, *e.g.*, a threshold
of a screened method, would be inactive in every other configuration of the
driver. Forwarding it in the branch that makes that choice, rather than with
``set_target``, keeps the default configuration free of such reports.

A wiring request marked ``required()`` must take effect. If it would be
inactive, or a user's setting overrides it, resolving throws, with the same
message that would have been recorded. Since changing an input of a driver can
switch branches, locking the ``CallGraph`` checks again. Driver authors use
``required()`` for settings where doing nothing would give wrong results,
rather than results the setting does not apply to.

``CallGraph::inactive_settings()`` returns the inactive settings, and is
up to date after every change to the ``CallGraph``, so a user can see which
settings would have no effect before paying for a calculation. The user's own
settings are checked when they are made, so a typo in a user's setting is an
error at once.

A setting that targets "D" still applies if "D" is reachable some other way,
*e.g.*, if "F" also calls "D". Targets name modules, not places in the call
graph (see `Identifying Modules in the Call Graph`_).

Identifying Modules in the Call Graph
-------------------------------------

A target is identified by the key of the module in the ``ModuleManager``, and
refers to the node of that module in the driver's region. The key is found
when the driver is resolved, and every node remembers the key of the module
it came from. Users address settings differently, by name or by path (see
:ref:`call_graph_class_design`), since a user sees the graph, while a driver's
developer knows only the keys of the modules the driver assumes.

Trying Other Settings
---------------------

A driver's settings are applied to a ``CallGraph``, never to the driver or to
the ``ModuleManager``'s modules, and the ``ModuleManager``'s modules are never
locked. To try other settings, the user either configures the module again
and resolves it again, or configures an unlocked copy of a ``CallGraph``:

.. code-block:: c++

   auto cg = mm.resolve("QCUP SCF");
   auto e0 = cg.run_as<simde::AOEnergy>(aos, sys);

   auto cg2 = cg.unlocked_copy();
   cg2.change_input("UQ Type", "interval");
   auto e1 = cg2.run_as<simde::AOEnergy>(aos, sys);

The results of nodes whose state did not change are reused through
memoization (see :ref:`call_graph_state_design`). To keep a configuration in
the ``ModuleManager``, the user copies the driver with ``copy_module`` and
changes the copy.

Because the requests are applied when resolving, changes the user makes to the
``ModuleManager``'s modules beforehand, *e.g.*, a basis-set threshold, are
picked up by the driver.

Nested Drivers
==============

A driver's region may contain other drivers. Every driver in a ``CallGraph`` is
applied to the same nodes, so nesting needs few rules:

- **Reaching through.** An enclosing driver may target any node in its region,
  including nodes below a nested driver. It configures a nested driver
  through the nested driver's inputs and submodules, or sets the nodes below
  the nested driver directly.
- **Innermost first, so the enclosing driver wins.** A nested driver is
  applied before the drivers around it. If an enclosing driver sets a target
  that a nested driver already set, the enclosing driver's value wins, and
  the nested driver's request is reported as overridden. If the nested
  driver's request is required, resolving throws. This mirrors how the user's
  settings override every driver's: the enclosing driver is a user of the
  nested driver, and is closer to the real user. The same holds when the
  drivers run: the nested driver copies the copies its enclosing driver made,
  and the enclosing driver's settings on them still win.
- **Everything is a setting of the CallGraph.** An input of a nested driver
  that the enclosing driver forwards to is linked, and so is listed under the
  enclosing driver's input. Every other input of the nested driver is free,
  and is listed by the ``CallGraph`` like the enclosing driver's. An
  enclosing driver therefore declares only the settings it does something
  with. It does not declare a setting only to pass it on, or only to test it,
  since its conditions can test a nested driver's inputs directly (see `What
  a Condition Tests`_).

For example, the QCUP SCF driver wraps the SCF driver, which has a ``"DFT
Functional"`` input. The QCUP SCF driver picks how it estimates the error of
the exchange-correlation grid from the functional, so one of its chains tests
``{"SCF", "DFT Functional"}``, the SCF driver's input. It declares no
``"DFT Functional"`` of its own. The SCF driver's input is free, the user sees
one ``"DFT Functional"``, and both drivers see the same value:

.. code-block:: c++

   auto cg = mm.resolve("QCUP SCF");
   cg.change_input("DFT Functional", "SVWN3");  // the SCF driver's input

An enclosing driver still declares an input of its own when it sets the
nested driver's input from something else, *e.g.*, from a choice of method
that sets several settings at once.

The modules that a nested driver binds by key are merged when the
``CallGraph`` is resolved, so they are in the enclosing driver's region too,
and the enclosing driver can target them.

An earlier version of this design forbade targeting modules below a nested
driver, so that nested drivers were opaque. That ruled out a driver which
adds uncertainty quantification to the SCF driver: the SCF driver chooses,
*e.g.*, the Fock operator, while the enclosing driver must set the integrals
and the diagonalizer below it. Exposing every such setting as an input of the
SCF driver would have merged the two drivers. A later version allowed it, but
applied each driver separately, outermost first, and needed rules to stop a
nested driver from undoing its enclosing driver's settings.

Drivers and Plugins
===================

A driver is added to a plugin like any other module. It usually needs modules
from other plugins, *e.g.*, a driver in ``MyPlugin`` that needs
``ProviderA``'s ``"A helper"``. The plugin's preferred providers handle this,
so a driver can live in a plugin that does not load the other plugins it
targets.

- **Choices from other plugins are submodules of the driver.** A module from
  another plugin is chosen by a submodule of the driver, wired to where it is
  used, rather than by a default in the driver's constructor. The plugin sets
  its default with ``default_submod_from``, as for any of its modules:

  .. code-block:: c++

     // In the driver's constructor
     add_submodule<MyPT>("Driver");  // the module this driver configures
     add_submodule<HelperPT>("Helper").set_target("My step", "Helper");

     // In MyPlugin's constructor
     add_module<MyConfigurableDriver>("My configurable driver");
     change_submod("My configurable driver", "Driver", "My driver");
     default_submod_from("provider_a", "My configurable driver", "Helper",
                         "A helper");

- **Missing providers leave the driver not ready.** If no preferred provider
  for a submodule is loaded, the submodule stays unset, and the driver is not
  ready, like any other module with an unset submodule. Resolving it fails
  with the list of unset submodules, so the user knows which modules to load
  or supply.
- **Defaults in the constructor only name the plugin's own modules.** The
  default of a driver's submodule and the module of ``set_submod`` are named
  directly and have no fallback when a provider is not loaded, so they should
  be modules from the driver's own plugin.
- **Targets may be in other plugins.** Targets are the driver's assumptions
  about the call graph (see `Driver Considerations`_), so they often name
  modules from other plugins. Such targets should use qualified keys, *e.g.*,
  ``{"provider_a", "A helper"}``, so that another plugin with a module of the
  same key can not make them ambiguous. If the target's plugin is not loaded,
  the setting is inactive, as if the user had swapped the module out (see
  `Missing Targets`_). The user may have supplied a replacement from another
  plugin on purpose.
- **Defaults are applied before requests are resolved.** The
  ``ModuleManager`` applies defaults in ``wire_defaults``, with the plugin
  source, and a driver's requests are applied when a ``CallGraph`` is
  resolved, which is after ``wire_defaults``. The resolution therefore sees
  every default that the loaded plugins set, both for the driver's own
  submodules and for the modules below it, and the driver's requests
  override them.

Python
======

Python modules derive from ``pluginplay.ModuleBase``. Python drivers derive
from ``pluginplay.DriverBase``, which is exported with a trampoline class like
``ModuleBase``'s. In ``__init__`` they call ``add_input`` and
``add_submodule``, which return the Python bindings of ``DriverInput`` and
``DriverSubmodule``, *e.g.*,
``self.add_input("Tolerance").set_default(1e-8).set_target("My step",
"Tolerance")``, and ``when`` and ``wire_memoization``. ``CallGraphRequest`` is
exported read-only, so Python users can inspect a driver's requests, and
``CallGraph`` is exported, so they configure a driver's settings as C++ users
do. No new ownership rules are needed, since drivers are modules. Both the
C++ ``ModuleManager::run_as`` and the Python ``ModuleManager.run_as`` resolve
a ``CallGraph`` and run it, so both run drivers with their settings.

**********************
Further Considerations
**********************

- **A Driver class.** An earlier version of this design had a ``Driver`` class,
  derived from ``Module``, for the user's API, and a ``DriverPIMPL`` for the
  user's requests. Both were dropped. A later version had user requests,
  added through ``Module::call_graph_request()`` and stored in
  ``ModulePIMPL``. They were dropped too: users now set the targets directly,
  as settings of the ``CallGraph`` or of the ``ModuleManager``'s modules.
- **Memoization.** A node reuses results of another node, or of a previous
  ``CallGraph``, exactly when its state, and the state of everything below
  it, is the same. This relies on the fingerprints of
  :ref:`call_graph_state_design`, which replace submodule UUIDs in
  memoization keys.
- **Running a driver outside the ModuleManager.** A driver's requests name
  modules by key, so a driver whose ``ModuleGraph`` is not held by a
  ``ModuleManager`` can only be resolved if every module its requests name is
  already linked. Most requests name modules that are already reachable from
  the driver. Only a module named by ``set_submod`` or a submodule default,
  that is not already reachable, truly needs the ``ModuleManager``.
- **Fixed wiring.** Earlier versions of this design had fixed wiring at the
  top level of the constructor, which set a target to a value the user could
  not see. It was removed because every such value is better as an input or
  submodule of the driver, with the value as its default. Fixed wiring
  protected nothing, since users could overrule it anyway, and it competed
  with conditional wiring for the same targets, which needed a precedence
  rule. Fixed values remain only in conditional chains.
- **Wiring functions.** Earlier versions of this design wired a driver's
  inputs with ``wire_input(module_key, target_input_key, input_key)``, plus an
  overload taking a default value that also added the input. The two forms
  were told apart only by their number of arguments, so a string default
  could be mistaken for a key. ``set_target`` on the input that
  ``add_input`` returns replaces both, and keeps everything about an input of
  the driver in one statement.
- **Inputs that run_ reads.** A driver's ``run_`` may read an input that is
  also forwarded only in branches. PluginPlay can not see what ``run_`` reads,
  so it reports such an input as inactive when its branches are not taken and
  the user changed it. An input that ``run_`` reads should not also be
  forwarded only in branches, or a way to mark it as read by ``run_`` is
  needed.
- **Wiring callbacks.** A virtual ``wire_(inputs, wiring)`` on ``DriverBase``,
  the wiring counterpart of ``run_``, could see all of a driver's inputs and
  add wiring requests with arbitrary logic. It is left out for now in favor of
  dispatch drivers (see `Complicated Choices`_), since a callback can not be
  inspected without running it. It can be added later if dispatch drivers
  prove cumbersome.
- **Paths.** Targets refer to a module by key. Users address settings by
  name or path (see :ref:`call_graph_class_design`). Letting a driver's
  targets use paths, *e.g.*, ``"Loop/Fock matrix builder/J builder"``, to
  target one place in the call graph is left for later.
- **Existing driver modules.** Modules like ``"SCF Driver"`` keep working
  unchanged. They become drivers in this sense only if their class is changed
  to derive from ``DriverBase``, *e.g.*, by switching from ``DECLARE_MODULE``
  to ``DECLARE_DRIVER``. Whether some of them should is a separate question for
  each repository.
