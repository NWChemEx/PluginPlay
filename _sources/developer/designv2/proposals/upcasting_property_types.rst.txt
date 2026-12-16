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

.. _designv2_upcasting_property_types:

########################
Upcasting Property Types
########################

.. note::

   This is a proposal. It is not part of the second design, which runs a
   module only as the property type it satisfies (see
   :ref:`designv2_property_type`).

.. note::

   This proposal is essentially a dump of a Claude design discussion and is not
   a polished design document. It is intended as a starting point for picking
   the design process back up.

This page proposes how a module that satisfies a derived property type can be
used where a base of that property type is expected, *i.e.*, how a module can
be *upcast*. Each input that the derived property type adds is *demoted* to
the result of a submodule.

*****************
Statement of Need
*****************

A property type may be derived from another by adding inputs. For example,
``TotalEnergy`` takes a chemical system and returns an energy, and
``AOEnergy`` derives from it by adding an AO basis set as an input. Most
energy methods need a basis set, so it is natural to write them as
``AOEnergy`` modules. A caller that only has a chemical system, however,
expects a ``TotalEnergy``.

Without upcasting, the only way to bridge the two is a ``TotalEnergy``
module whose first step is to build a basis set, and which then calls an
``AOEnergy`` submodule. Every such bridge repeats the same code, and the
caller must know to insert it.

**************
Considerations
**************

#. **The conversion is standard.** How an added input is provided is decided
   once, by the derivation, not by each module or caller.
#. **No code is duplicated.** One adapter converts every derived property
   type to its base.
#. **Inheritance works.** A module of a derived property type can be bound
   wherever its base is expected, including through several derivations.
#. **The rules of the second design hold.** Every module still satisfies one
   property type, and every input still comes from a caller (see P7 of
   :ref:`designv2_statement_of_need`).

********
Strategy
********

Providers
=========

For every input a derived property type *D* adds, the derivation also
defines, without any code from the property type's author:

- a **provider property type**, whose inputs are all the inputs of *D*'s
  base, and whose result is the added input. For ``AOEnergy`` this is
  "chemical system in, AO basis set out"; and
- a **standard submodule name** for the provider, which is the name of the
  added input, *e.g.*, ``"AOs"``.

A plugin registers a default module for a provider property type, *e.g.*, a
module that builds an AO basis set from the molecule and a basis-set-name
parameter.

The Upcast Adapter
==================

One generic adapter, written once, upcasts a module of *D* to *D*'s base. It
satisfies the base property type and has:

- a ``"Wrapped"`` submodule, bound to the module of *D*; and
- one provider submodule per input *D* adds, under its standard name, bound
  by default to the registered provider.

When it runs, it calls each provider with the base inputs, adds the provided
values to them, runs the wrapped module as *D*, and returns the results of the
base property type.

Binding
=======

Binding a module of a derived property type to a submodule which expects a
base property type inserts the adapter automatically, once per derivation
step, so chains of derivations compose. The adapter is an ordinary module of
the module graph: its provider is a configuration binding which can be
inspected and changed, *e.g.*, at ``Energy/AOs``, and the provider's
parameters, *e.g.*, the basis set name, are parameters of the module graph.
For example, a module of ``GridAOEnergy``, derived from ``AOEnergy`` by adding
an integration grid, bound where a ``TotalEnergy`` is expected becomes:

.. code-block:: text

   Energy = Upcast<AOEnergy -> TotalEnergy>
     AOs     = Basis builder                  (basis name = sto-3g)
     Wrapped = Upcast<GridAOEnergy -> AOEnergy>
       Grid    = Grid builder                 (given the system and the AOs)
       Wrapped = DFT                          (a GridAOEnergy module)

A caller that already holds an added input binds a constant module made from
it to the provider. The constant module returns the added input only for the
base inputs it was made for. For other base inputs it calls the provider it
replaces, so, *e.g.*, a basis set made for one geometry is not silently used
for a displaced one; the basis builder makes a new one instead.

The other direction is refused: a module of a base property type can not be
bound where a derived one is expected, since it would have to ignore inputs
its caller provides.

**********************
Further Considerations
**********************

- **One provider per added input, or one per derivation step?** Per input is
  finer grained and names itself after the input. Per step, *i.e.*, one
  provider returning all the inputs a derivation adds, is easier to express
  as a C++ template of the derived property type, and suits inputs which only
  make sense together.
- **Provider inputs.** Giving a provider all the base inputs is what lets the
  provider property type be generated. A provider which needs only part of
  them, *e.g.*, the molecule of a chemical system, extracts it itself.
- **Name collisions.** The standard submodule name can collide with a name
  the derived module already uses. The derivation may need a way to choose
  another name.
- **Paths.** The adapter adds a ``"Wrapped"`` level to the paths of the
  variables of the module it wraps. Paths that are unique suffixes hide it,
  but adapters could be made transparent to paths instead.
- **Results.** Results that the derived property type adds are dropped, since
  the caller of the base property type can not receive them.
- **Status.** The design has been prototyped outside of PluginPlay, with
  type-erased values, including a chain of two derivations, a constant
  provider, and the refusal of the other direction. The prototype's constant
  provider rejects other base inputs instead of calling the provider it
  replaces.
