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

.. _designv2_dispatch_tables:

###############
Dispatch Tables
###############

.. note::

   This is a proposal. It is not part of the second design, in which a
   module that dispatches on the type of an input is written by hand.

This page proposes a module implementation, shipped with PluginPlay, which
dispatches to one of several submodules based on the inputs it is called
with. It addresses the dispatch modules of P6 in
:ref:`designv2_statement_of_need`.

*****************
Statement of Need
*****************

Some modules do no work of their own. For example, a module which computes
AO integrals looks at the operator inside the braket it is given, *e.g.*,
overlap, kinetic, nuclear attraction, or electron repulsion, gives the braket
to the submodule for that operator, and returns its result. Every such module
repeats the same code: one submodule per case, a visitor which finds the
case, and the forwarding.

**************
Considerations
**************

#. **No new concept.** A dispatch table is a module implementation, so it is
   configured, inspected, and run like any other module.
#. **Every case is a submodule binding.** The module of each case can be
   inspected and changed, and a parameter all cases share can be bound by one
   overlay rule whose path has a wildcard.
#. **The key is computed from the inputs.** It is often the type of an input,
   but not always; for AO integrals it is the type of the operator inside the
   braket input.

********
Strategy
********

A developer declares a dispatch table with the property type it satisfies, a
function which computes the key from the input bindings, and one entry per
case, each naming a submodule:

.. code-block:: c++

   auto ao_ints = pluginplay::dispatch<simde::EvaluateBraKet<aos_op_aos>>(
                      [](const auto& braket) { return braket.op(); })
                    .on<simde::type::s_e_type>("Overlap")
                    .on<simde::type::t_e_type>("Kinetic")
                    .on<simde::type::v_en_type>("Nuclear")
                    .on<simde::type::v_ee_type>("ERI");

In a module graph it is an ordinary module whose submodules are the cases:

.. code-block:: text

   AO integrals = Dispatch<EvaluateBraKet<aos, op, aos>>
     Overlap = Libint Overlap
     Kinetic = Libint Kinetic
     Nuclear = Libint Nuclear
     ERI     = Libint ERI2

When it runs, it computes the key from the input bindings, runs the
submodule of the matching case, and returns that submodule's result bindings.
If no case matches, it throws.

**********************
Further Considerations
**********************

- **The cases satisfy more specific property types.** The table takes a
  braket with any operator, while the module for overlap takes a braket with
  an overlap operator. Calling a case therefore converts, *e.g.*, downcasts,
  part of the inputs. The conversion is written once per family of property
  types, as part of the key function, not once per dispatching module.
- **The default key** could be the dynamic type of one input, so that the
  common case needs no key function.
