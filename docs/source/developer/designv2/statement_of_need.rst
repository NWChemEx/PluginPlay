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

.. _designv2_statement_of_need:

#################
Statement of Need
#################

PluginPlay's first design defined four main abstractions:

- Inputs. These are values that go into a module. They are provided by a user,
  a calling module, or a plugin-developer.
- Results. These are values that are returned from a module to the caller.
- Modules. These are the building blocks of a computation. They are
  algorithms which may expose hooks to call other modules.
- Plugins. These are collections of modules, and provide default wiring/inputs
  for the modules in that collection.

One of the larger problems with the first design was that it was very rigid.
Inputs were the only way to pass information into a module. Results were the
only way to pass information out, etc. This rigidity makes it hard to reuse
information, non-locally throughout the call graph.

This page records the needs that drove the second design, so that the second
design can meet them with fewer and more general pieces.

******************************************
Motivating Example: Iterative Optimization
******************************************

A very common numerical algorithm is iterative optimization. Assume we have a
function :math:`f(x)` that we want to minimize with respect to :math:`x`. We
usually do this by starting with an initial guess :math:`x_0`, and then
evaluating :math:`g(x_{n}) = x_{n+1}` to get a new guess :math:`x_{n+1}`, where
:math:`g` is a function that usually depends on :math:`f`. This process
is repeated until we reach a fixed point, i.e., :math:`x_{n+1} \approx x_n`. At
convergence we have found a local minimum of :math:`f`, :math:`x^*`.

A common tactic for efficiently finding :math:`x^*` is to first use a crude
approximation of :math:`g`, :math:`g_{\text{crude}}`, to get a better guess
for :math:`x^*`. Then we use a more accurate approximation of :math:`g`,
:math:`g_{\text{accurate}}`, to converge to :math:`x^*`.

The aforementioned iterative optimization algorithm needed several things:

#. **Two different configurations**. One evaluation of :math:`g`
   will use "crude" settings and the other will use "accurate" settings.
   It is reasonable to have the module for the overall optimization reuse the
   same module for :math:`g`. In this scenario, the overall optimization module
   needs to be able to configure the settings of :math:`g` differently for each
   evaluation.
#. **Wiring chosen by a setting.** Though it wasn't explicitly stated in the
   example above, one can easily imagine that there are also multiple ways to
   evaluate :math:`f`. It would be nice if the overall optimization module can
   choose the submodule for :math:`f` based on a setting.
#. **A result used as an input.** The first pass's converged result becomes the
   input for the second pass. If the module for :math:`g` takes the guess as an
   input this is a non-issue. However, it is reasonable to design :math:`g`
   such that it encapsulates the guess. In this case, using the result of the
   first pass as the guess for the second pass becomes more difficult.
#. **One place to set every setting.** To be user-friendly, we wanted the
   user to only need to configure the overall optimization module, and not have
   to worry about propagating settings down to the submodules.
#. **Wrap an existing module.** In the accurate pass we may want to augment
   :math:`f` rather than replace it, e.g., attach an estimate of its error,
   add a correction, or record each evaluation. The module that does this
   needs to call whichever :math:`f` was chosen (need 2), so it must be put
   *around* the existing submodule, not in place of it.


Using the first design, our optimizer module introduced a new concept: a
"driver" module. The driver module was responsible for configuring the modules
below it. We then used the following approaches to meet the needs of the
iterative optimization algorithm:

.. list-table::
   :header-rows: 1
   :widths: 25 35 40

   * - Need
     - Mechanism
     - Cost
   * - Two different configurations
     - A nested driver, whose wiring applies only below it
     - A driver module that exists only to scope the wiring. Its default
       submodules are declared again
   * - Wiring chosen by a setting
     - ``when``/``otherwise`` chains, required targets, and checks that no
       other driver sets the tested setting
     - A small language inside the driver's constructor, with rules about
       which driver wins and when a condition is evaluated
   * - A result used as input
     - A second property type with an optional input
     - A property type and an input that exist only to pass the result along
   * - One place to set every setting
     - Inputs re-declared on the outer driver and forwarded inward
     - Every setting of the second pass is declared twice
   * - Wrap an existing module
     - Rebinding the submodule to an augmenting module that has its own
       default inner module
     - The inner module is chosen by the plugin's defaults, not by the
       wiring's setting, so the user must keep the two in sync

The goal of the second design is that such an optimization module can be
achieved by simply: running the crude approximation, copying the crude
approximation module, rewiring the copy for the accurate pass, using the result
of the crude approximation as a guess for the accurate pass, and running the
accurate pass.

******************************
Pain Points Across the Plugins
******************************

A survey of several plugins found the following problems. Each has an
identifier.

P1. Shared Intermediates
========================

Several modules need the same intermediate quantity. Since intermediates are
typically computed by a call to a submodule of the module (i.e., intermediates
are not passed in or returned), the submodules duplicate work. The original
design placed the onus on memoization in order to avoid the duplication, but
memoization is also a pain point (see next pain point).

P2. Memoization
===============

Memoization is a technique to avoid recomputing the same quantity multiple
times. It was originally added to address P1, but then became a pain point
itself. Memoization requires us to be able to compare inputs for equality. While
techniques like hashing can be used to avoid expensive comparisons, they are
not always implemented which leads to many objects being expensive to compare.
Another problem is polymorphic comparisons. ``operator==`` is usually
implemented per type and only compares the state of that type (and its base
types). The way memoization was implemented made it so the entire call graph
relied on it. It still has its uses, but it should be applied more judiciously.

P3. State Across Calls
======================

Some algorithms keep state from one call to the next, but modules are
supposed to be stateless. Some modules broke this contract and kept local state.
Others were forced to rebuild that state on every call (relying on memoization
to avoid the rebuild; though this does not work if the state needs to be updated
each call).

P4. Type Conversion
===================

Property types define type-specific inputs. This requires the property type
creator to settle on a type for each input. Imagine a module that diagonalizes
a matrix. The property type must settle on a matrix type; however, there is no
universal matrix type. While an ecosystem may agree on a single matrix type,
trying to reuse the module in a different ecosystem may require conversions
to/from the property type's matrix type. Within the original design, one
solution is to wrap the original module in a new module where the outer module
satisfies a conceptually similar property type (but defined in terms of
different types) and converts to/from the original module's types.

P5. Copying to Reconfigure
==========================

To support memoization, modules are locked after their first call. This means
that to reconfigure a module it must be copied. Unfortunately, the copy does
not simply slip into the same wiring as the original. Instead, the entire
wiring needs to be copied as well. This is particularly painful when combined
with the other configuration mechanisms, i.e., the final state of a module is
determined by the order in which the wiring/configurations are applied and may
require a significant amount of copying just to get the right configuration.

P6. Dispatch Modules
====================

Some modules only serve to dispatch to other modules. One example is a
module that takes an input via its base type and then dispatches to a specific
module based on the input's derived type. In many cases, the modules that are
dispatched to share settings. Needing to configure each of the dispatched-to
modules separately is a pain point.

P7. Modules With Several Property Types
=======================================

A module could satisfy more than one property type, but it is only ever run as
one of them at a time. When run as one property type, the inputs of the other
property types are not provided, so the module has to obtain them some other
way, *e.g.*, by making them optional parameters.

Deriving property types from one another is the same problem in another
form. For example, assume that we derive a property type ``Derived`` from a
property type ``Base`` with the idea that the inputs and results of ``Derived``
are a superset of the inputs of ``Base``. The inheritance relationship implies
that ``Derived`` should be usable as a ``Base``, but if ``Derived`` needs an
input that ``Base`` does not have, then it will not be ready to run as a
``Base``. Deriving property types remains useful for building new property
types and works well as long as users do not think of the derived property type
as having a "is-a" relationship with the base property type.
