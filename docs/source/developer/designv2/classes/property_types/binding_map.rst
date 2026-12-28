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

.. _designv2_binding_map:

##########
BindingMap
##########

A ``BindingMap<T>`` holds the bindings of a set of variables, one
``Binding<T>`` per variable (see :ref:`designv2_binding`), and finds them by
name. The inputs to a module call, as well as the call's results, are each a
``BindingMap<Field>``. The parameters of a module are a
``BindingMap<Parameter>``.

The first design uses ``type::input_map`` and ``type::result_map``, which are
``utilities::CaseInsensitiveMap`` objects holding ``ModuleInput`` and
``ModuleResult`` objects.

*****************
Statement of Need
*****************

Bindings are nearly always used as a set: a caller binds all of the inputs, a
module returns all of its results, and a module is ready only if all of its
parameters are bound. The rules for such a set are the same for each kind of
variable: names are unique, lookup ignores case, and errors should name the
variables involved. ``BindingMap`` implements these rules once, so that
property types, module implementations, and modules do not have to.

**************
Considerations
**************

The considerations are numbered so that discussions can refer to them. Those
marked *(v1)* are met by the first design. Those marked *(new)* are not.

BM1. Lookup ignores case *(v1)*
   ``"Threshold"`` and ``"threshold"`` name the same variable. The name is
   printed as it was declared.

BM2. Unique names *(v1, changed)*
   Two variables whose names differ only by case can not be in the same map.
   Adding the second is an error; in the first design it is ignored or
   replaces the first, depending on which function of the map is used.

BM3. Keeps the order of declaration *(new)*
   The fields of a property type are ordered (see
   :ref:`designv2_property_type_class`), and documentation should list
   parameters in the order the developer chose. The first design's maps are
   sorted by name, so the order has to be kept elsewhere.

BM4. Only declared variables *(new)*
   A binding can only be made for a variable which is in the map. Looking up
   any other name is an error, which lists the names in the map, since the
   usual cause is a misspelled name. There is no ``operator[]``: that of the
   first design's maps silently adds an entry for a name which is not found.

BM5. Unbound variables *(v1)*
   The map can say whether all of its variables are bound, and if not, which
   are unbound. A module uses this for its parameters, and PluginPlay uses it
   to check that a caller made every input binding and that a module made
   every result binding (see FD1 of :ref:`designv2_field`).

BM6. Cheap to copy *(new)*
   Copying a map copies its bindings, which share their values and
   declarations (see B2 and B5 of :ref:`designv2_binding`). Changing one
   parameter of a module therefore copies a few pointers per parameter. The
   exception is a map of inputs which contain read-only references to the
   caller's objects: copying it deep copies those objects (see B6 of
   :ref:`designv2_binding`). Such a map should be passed by reference.

BM7. Equality *(v1)*
   Two maps are equal if they have the same variables, ignoring the case and
   the order of the names, and the bindings of each variable are equal. Modules
   compare their parameters this way (see :ref:`designv2_module`), and
   constant modules compare the inputs of a call with those of their entries
   (see :ref:`designv2_constant_module`).

BM8. Python parity *(v1, changed)*
   Python can look up bindings, iterate over them, and compare maps.

Not required
============

- **Removing a variable.** The variables are fixed by the property type or
  the module implementation. Unbinding a variable does not remove it.
- **Names shared between maps.** A parameter may not have the same name as a
  submodule (see PD1 of :ref:`designv2_parameter`). They are in different
  maps, so the module implementation checks this.
- **Serialization.** As for ``AnyValue``.

****************
Existing Options
****************

- ``utilities::CaseInsensitiveMap``, a ``std::map`` with a case-insensitive
  comparison, meets BM1, but is sorted by name (BM3), and its ``operator[]``
  adds entries (BM4). Its key would repeat the name which the declaration
  already holds.
- ``std::unordered_map`` does not keep the order either (BM3).
- A ``std::vector<Binding<T>>`` keeps the order, but leaves everything else to
  its users.

``BindingMap`` wraps a ``std::vector<Binding<T>>``.

******
Design
******

.. code-block:: c++

   template<typename T>
   struct ClassTraits<BindingMap<T>> : ClassTraits<Binding<T>> {
       using binding_type   = Binding<T>;
       using container_type = std::vector<binding_type>;
       using const_iterator = typename container_type::const_iterator;
       using name_list      = std::vector<typename ClassTraits<T>::string_type>;
   };

   template<typename T>
   class BindingMap {
   private:
       using traits_type = ClassTraits<BindingMap<T>>;

   public:
       using string_type        = typename traits_type::string_type;
       using size_type          = typename traits_type::size_type;
       using const_variable_ptr = typename traits_type::const_variable_ptr;
       using binding_type       = typename traits_type::binding_type;
       using const_iterator     = typename traits_type::const_iterator;
       using name_list          = typename traits_type::name_list;

       // Copying, moving, and the default constructor are the compiler's

       binding_type& add(const_variable_ptr variable);         // BM2, unbound

       size_type count(const string_type& name) const noexcept; // BM1
       binding_type& at(const string_type& name);               // BM1, BM4
       const binding_type& at(const string_type& name) const;

       size_type size() const noexcept;
       const_iterator begin() const noexcept;                   // BM3
       const_iterator end() const noexcept;

       bool ready() const noexcept;                             // BM5
       name_list unbound() const;                               // BM5

       bool operator==(const BindingMap& rhs) const;            // BM7
       bool operator!=(const BindingMap& rhs) const;

   private:
       typename traits_type::container_type m_bindings_;
   };

``add`` puts an unbound variable at the end of the map, and returns its
binding. It throws if a variable with the same name, ignoring case, is already
there. The name ``add`` is deliberately chosen to distinguish it from the
standard container operations. It is not called ``push_back`` or ``insert``
because it takes a variable, not the binding to add (also a duplicate name would
not be an error for ``push_back`` or ``insert``).

``at`` compares names one by one. The maps hold a handful of variables, so a
second container to speed up the lookup is not worthwhile (`YAGNI`_). The name
is the one in the declaration, so there is no key which could disagree with
it. For the same reason, iterating gives bindings, and not pairs of a name and
a binding as in the first design:

.. code-block:: c++

   for(const auto& b : parameters)
       if(!b.has_value()) std::cout << b.variable().name() << " is unbound\n";

An owner which does not want its bindings changed, *e.g.*, a module, hands out
a ``const BindingMap&``, through which nothing can be bound.

Use by Modules
==============

A module implementation has a ``BindingMap<Parameter>``, in which only the
parameters with a default are bound. A module made from the implementation
starts with a copy of that map, so it has all of its bindings in one place,
and reading a parameter never has to fall back to a default. The module
implementation's map is not changed by this, so it can still be used to find,
or restore, a default.

Python
======

.. code-block:: python

   params = module.parameters()  # a pp.ParameterBindingMap

   params.at("threshold").value()
   "Threshold" in params         # True
   len(params)
   params.ready()
   params.unbound()              # a list of names

   for b in params:              # in the order of declaration
       print(b.variable().name(), b.has_value())

As for ``Binding``, there is one exported class per kind of variable:
``pp.FieldBindingMap`` and ``pp.ParameterBindingMap``.

**********************
Further Considerations
**********************

- **Assigning to a binding in a map.** ``Binding`` can be assigned to, and
  assigning also replaces its variable, so
  ``map.at("A") = map.at("B")`` would leave two bindings named ``"B"`` in the
  map. The first design has the same problem. ``map.at("A").change(value)`` is
  the way to bind ``"A"``. If this turns out to be a common mistake, ``at``
  can return a proxy which can not be assigned to.

.. _YAGNI: https://nwchemex.github.io/author/principles/yagni/
