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

.. _designv2_overview:

########
Overview
########

This page summarizes how the second design of PluginPlay differs from the
first. Each difference is stated briefly. The pages that follow say why it is
needed (:ref:`designv2_statement_of_need`), define the terms it uses
(:ref:`designv2_concepts`), and say what it must be able to do
(:ref:`designv2_operations`).

.. note::

   This page uses terms defined in :ref:`designv2_concepts`, many of which are
   new to version 2.0 or have been formalized in creating version 2.0.

*****************************
Key Architectural Differences
*****************************

The module graph is an inspectable model of the calculation
===========================================================

Resolving a module gives a module graph: every submodule is bound, every
driver has configured its subtree, and the result is checked to be ready to
run. Before anything runs, the user can inspect every configuration binding
of the module graph, and change any of them, by its path. The user does not
have to propagate settings by hand because the module graph can do it for
them. While the calculation runs, drivers may only rewire within the module
graph, so every module that can run is known before the run. What drivers
decide while the calculation runs is recorded in the run trace.
See :ref:`designv2_module_graph` and :ref:`designv2_run_trace`.

Modules are immutable values
============================

A module is never modified. A change to a module is an overlay, and applying
the overlay returns a new module, which shares every part the overlay did not
touch with the old one. Since no module is ever modified, no module needs to
be locked, and reconfiguring a module does not mean copying it and its
wiring. See :ref:`designv2_module`.

Every change is an overlay
==========================

The user, plugins, and drivers all change configuration bindings by applying
overlays, and by no other means. An overlay is an ordered list of rules. Each
rule names variables by a path, possibly with wildcards, and binds them to a
value. The value may also wrap the module that is already bound, *e.g.*, to
convert between type systems or to add a correction, without replacing it. A
plugin names a configuration as a variant, *i.e.*, a base module plus an
overlay, rather than as a copy of the base module. See
:ref:`designv2_overlay` and :ref:`designv2_variant`.

Drivers automate overlays
=========================

Only drivers change the configuration bindings of the modules below them. A
driver configures its subtree before the calculation runs, as a pure function
of configuration bindings, so its overlay can be previewed. A driver may also
rewire its submodules while it runs, from data, but may bind only its own
submodules and constant modules. See :ref:`designv2_driver`.

Everything stays inside PluginPlay
==================================

Every module that can run is a module of the module graph, so the framework
can show it, configure it, and trace it. Modifications to the graph should not
be hidden in objects PluginPlay can not see (e.g., v1's lambda modules),
because this prevents PluginPlay from propagating the changes.

Memoization is opt-in and targeted
==================================

The framework no longer memoizes every call. A constant module, placed by a
driver or by the user, returns stored results for chosen input bindings and
passes every other call on to the module it replaces. If general memoization
returns to PluginPlay, it belongs to the module graph, *i.e.*, it applies to
one calculation, and is not long-term storage. See
:ref:`designv2_constant_module`.

Inputs come from callers; everything else is configuration
==========================================================

A module satisfies exactly one property type, so a caller always provides
every input the module needs. A value which only some implementations need is
a parameter, or is obtained from a submodule, not an optional input. Call
bindings, *i.e.*, inputs and results, are made only by the caller and the
module. Overlays change only configuration bindings, *i.e.*, parameters and
submodules. See :ref:`designv2_variables_and_bindings` and
:ref:`designv2_property_type`.

The binding that wins does not depend on order
==============================================

When several configuration bindings are made for the same variable, the one
that wins is decided by a fixed order of importance, not by the order in which
they were made. A user's binding always wins, and an outer driver's binding
beats an inner driver's. Plugins carry only implementations and variants,
and default submodules are looked up when a module graph is resolved, so
plugins may be imported in any order. See
:ref:`designv2_variables_and_bindings`.
