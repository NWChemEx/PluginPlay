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

.. _designv2_constant_module_class:

###############
Constant Module
###############

A constant module returns stored results for chosen input bindings, and passes
every other call on to the module it replaces (see
:ref:`designv2_constant_module`). It is an ordinary ``Module`` (see
:ref:`designv2_module_class`), whose implementation holds the stored results.
This page designs that implementation, and the functions which make a constant
module.

The first design has no constant modules. Its ``make_facade`` makes a module
which returns the same results whatever its inputs are.

*****************
Statement of Need
*****************

By design, module implementations should behave like black boxes, meaning
each module should be able to compute its results from its inputs regardless of
whether it is the only module in the graph or not. This can be at odds with
performance because a module can not rely on reusing previously computed
intermediates. More formally, it is often beneficial to have an existing result
reach a module which would otherwise compute it (see P1 and P3 of
:ref:`designv2_statement_of_need`). In the first design, the result could be
passed as an extra, optional input, or found by memoizing every call (P2). In
this design a module satisfies exactly one property type, which complicates the
use of optional inputs (P7), and framework-wide memoization is being avoided.
PluginPlay therefore needs a way to conditionally avoid calling a submodule
without changing the caller's source code. This can be accomplished by
introducing modules which can:

- hold a non-locally forwarded result;
- only return a forwarded result for the inputs it was computed for;
- fallback to a module which can compute the result for different inputs; and
- can be bound wherever the module which computes the result can be.

**************
Considerations
**************

The considerations are numbered so that discussions can refer to them. The
first design has no constant modules, so all of them are marked *(new)*.

CM1. Entries *(new)*
   A constant module holds one or more entries. Each entry is a set of input
   bindings and the result bindings computed for them. Every input and result
   of the property type is bound in every entry. Two entries can not have
   equal inputs.

CM2. Exact matches *(new)*
   A call matches an entry if its input bindings are equal to the entry's
   (see BM7 of :ref:`designv2_binding_map`). Values are not compared with a
   tolerance, so a result is never returned for inputs which differ from
   those it was computed for, however little.

CM3. Passes other calls on *(new)*
   A call which matches no entry is passed on to the module the constant
   module replaces, with the same inputs. Its results are returned, and are not
   stored, so a constant module is not general memoization (see P2 of
   :ref:`designv2_statement_of_need`).

CM4. Nothing to pass on to *(new)*
   A constant module may replace no module, *e.g.*, if no module was bound
   where it is bound. A call which matches no entry is then an error, which
   names the property type.

CM5. Nesting *(new)*
   The module a constant module replaces may itself be a constant module. A
   nest behaves like one constant module which holds the entries of all of
   them. The outer module is checked first, so its entry wins if two hold
   entries for the same inputs.

CM6. A module like any other *(new)*
   A constant module satisfies the property type of the module it replaces,
   so it can be bound wherever that module can (see SM4 of
   :ref:`designv2_submodule`). The module it replaces is part of the module
   graph, so it can still be inspected and configured, and binding a constant
   module adds no module which computes anything (see
   :ref:`designv2_constant_module`).

CM7. Owns its entries *(new)*
   An entry's inputs may have been bound by reference, but the constant
   module outlives the call which made them, so it holds its own copies of
   them (see B6 of :ref:`designv2_binding`). A caller gets a copy of a stored
   result, since the constant module keeps it (see A13 of
   :ref:`designv2_any_value`).

CM8. Runtime *(new)*
   A stored result is returned on whatever runtime the constant module is run
   on. A result may be valid only on some runtimes, *e.g.*, a distributed
   tensor. The same is true of every input, so where such values may go is
   up to the code which passes them, *i.e.*, the driver or user which binds
   the constant module.

CM9. Python parity *(new)*
   A constant module can be made from Python, from bindings which hold Python
   objects, and behaves the same.

Not required
============

- **General memoization.** A constant module stores only the entries it was
  made with (CM3). Thus the developer is making a conscious choice to implement
  memoization for one or more specific results. General memoization, if it
  returns, belongs to the module graph (see :ref:`designv2_module_graph`).
- **Fast lookup.** Entries are compared one by one. A constant module holds a
  few entries, and values can not be hashed (see :ref:`designv2_any_value`).
- **Changing the entries.** A constant module is a module, so it is immutable.
  An entry is added by making a new constant module, or by nesting (CM5).
- **Answering every call.** A module which returns the same results whatever
  its inputs are, *e.g.*, the first design's ``make_facade``, is what CM2
  rules out. Outside PluginPlay, ``make_facade`` is not used.

****************
Existing Options
****************

- The first design's ``make_facade`` returns its results for any inputs
  (CM2).
- The first design's memoization stores the results of every call of every
  module, and finds them by hashing the inputs (CM3).
- An optional input, makes a module satisfy a second property type (see P7 of
  :ref:`designv2_statement_of_need`).
- A wrapping module, bound by an overlay (see :ref:`designv2_overlay`), holds
  the module it wraps as a submodule. A constant module is one, whose
  implementation PluginPlay provides.

The constant module is therefore new.

******
Design
******

A constant module is a ``Module`` whose implementation is a
``detail_::ConstantImplementation``. The module it replaces is bound to the
implementation's one submodule, ``"Replaced"``, so that the module graph sees
it, and overlays can reach it, as for any wrapping module (CM6).

.. code-block:: c++

   template<>
   struct ClassTraits<ConstantEntry> : CommonTypes {
       using input_map  = BindingMap<Field>;
       using result_map = BindingMap<Field>;
   };

   struct ConstantEntry {
       using input_map  = typename ClassTraits<ConstantEntry>::input_map;
       using result_map = typename ClassTraits<ConstantEntry>::result_map;

       input_map inputs;                                       // CM1
       result_map results;                                     // CM1
   };

   using constant_entry_list = std::vector<ConstantEntry>;
   using const_info_ptr      = std::shared_ptr<const PropertyTypeInfo>;

   Module make_constant_module(const_info_ptr property_type,
                               constant_entry_list entries);   // CM4
   Module make_constant_module(const_info_ptr property_type,
                               constant_entry_list entries,
                               Module replaced);               // CM3

   template<typename PT>
   Module make_constant_module(constant_entry_list entries);
   template<typename PT>
   Module make_constant_module(constant_entry_list entries, Module replaced);

The templates pass ``PT::info()`` to the other two. ``make_constant_module``
throws if:

- ``entries`` is empty, an entry does not bind exactly the inputs and results
  of the property type, or two entries have equal inputs (CM1); or
- ``replaced`` does not satisfy the property type (CM6).

It copies each entry's inputs, so that the entry owns them (CM7), makes the
implementation with ``make_implementation`` (see
:ref:`designv2_module_implementation_class`), and returns a ``Module`` made
from it with ``"Replaced"`` bound. Without ``replaced``, ``"Replaced"`` is bound
to a module which throws when it is run (CM4), so that the constant module is
ready to run (see M6 of :ref:`designv2_module_class`), and an overlay can wrap
another module with it.

.. code-block:: c++

   namespace detail_ {

   class ConstantImplementation : public ModuleBase {
   public:
       ConstantImplementation(const_info_ptr property_type,
                              constant_entry_list entries);

   private:
       result_map run_(const input_map& inputs,
                       const parameter_map& params,
                       const submodule_map& submods,
                       const runtime_type& runtime) const override;
       bool is_equal_(const ModuleBase& rhs) const noexcept override;

       constant_entry_list m_entries_;
   };

   } // namespace detail_

The constructor declares the property type, and the submodule ``"Replaced"``,
of that property type. It declares no parameters.

``run_`` compares ``inputs`` with the inputs of each entry, in order (CM2). If
one is equal, it returns a copy of that entry's results, which shares their
values, so that the caller's ``unwrap_results`` copies them out of the map
(CM7, see PT8 of :ref:`designv2_property_type_class`). Otherwise it returns
``submods.at("Replaced").run(inputs)`` (CM3). ``"Replaced"`` was given the
runtime of the call, like any submodule (CM8, see
:ref:`designv2_module_implementation_class`). A nest is checked from the
outside in, by this recursion (CM5).

Two constant implementations are equal if they have the same property type,
and their entries are equal, in the same order. The modules they replace are
compared by ``Module``, as the binding of ``"Replaced"`` (see M9 of
:ref:`designv2_module_class`).

``operator<<`` of the ``Module`` prints ``Constant (PT)``, where ``PT`` is the
name of the property type.

An example
==========

A driver which reports the mean and the variance of a data set computes the
mean, and then the variance. The variance module calls a submodule for the
mean, which would compute it again, so the driver binds the mean it already
has:

.. code-block:: c++

   // Variance gets the mean of its data from submodule "Mean"
   const auto& mean     = submods.at("Mean");
   const auto& variance = submods.at("Variance");

   auto mu = mean.run_as<Mean>(data);

   ConstantEntry entry{Mean::wrap_inputs(data), Mean::wrap_results(mu)};
   auto constant = pluginplay::make_constant_module<Mean>({entry}, mean);
   // ... bind constant to "Mean" of variance with an overlay
   auto var = variance.run_as<Variance>(data);

The variance module calls ``"Mean"`` with ``data``, and gets ``mu``, which saves
a pass over the data. If it were called with any other data, the module which
was bound to ``"Mean"`` would compute the mean. The variance module needs no
optional input for the mean, so it satisfies one property type (see P7 of
:ref:`designv2_statement_of_need`).

Python
======

.. code-block:: python

   import pluginplay as pp

   entry = pp.ConstantEntry(Mean().wrap_inputs(data), Mean().wrap_results(mu))
   constant = pp.make_constant_module(Mean(), [entry], mean)
   constant = pp.make_constant_module(Mean(), [entry])  # replaces no module

``pp.make_constant_module`` takes a property type object, the entries, and,
optionally, the module to replace, and calls the first two functions above
with the property type's ``PropertyTypeInfo``. The values of an entry may be
Python objects, which are compared with Python's ``==`` (see A8 of
:ref:`designv2_any_value`).

**********************
Further Considerations
**********************

- **Paths below a constant module.** A constant module puts ``"Replaced"``
  between the place it is bound and the module it replaces, so a path from
  above which named a variable of that module by its full path no longer
  matches it, while a suffix of the path, or a path with ``**``, still does.
  Wrapping modules have the same effect. This is settled with paths and
  overlays (see :ref:`designv2_path_class` and :ref:`designv2_overlay`).
- **Matching with a tolerance.** Inputs which differ by round-off, *e.g.*,
  a geometry read back from a file, do not match (CM2). If this is needed, a
  constant module could be given a comparison per input. It is left out until
  a driver needs it (`YAGNI`_).
- **Flattening nests.** A nest compares the inputs once per level (CM5).
  ``make_constant_module`` could merge the entries of a constant module it
  replaces instead, if deep nests appear in practice.

.. _YAGNI: https://nwchemex.github.io/author/principles/yagni/
