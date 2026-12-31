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

.. _designv2_property_type_info:

################
PropertyTypeInfo
################

A ``PropertyTypeInfo`` describes the subset of a property type's state (see
:ref:`designv2_property_type`) which is accessible at run time. This includes:
which property type it is, and the inputs and results it declares (including the
RTTI of the fields). The difference between ``PropertyTypeInfo`` and
``PropertyType`` is the state held by the C++ types of the fields. In Python,
which only has run-time state, ``PropertyTypeInfo`` is all of the knowable
state. ``PropertyTypeInfo`` objects are made when declaring a property type (see
:ref:`designv2_property_type_class`), and are what PluginPlay uses
to access the run-time state of the property type.

*****************
Statement of Need
*****************

Property types contain both compile-time and run-time state. On the C++ side,
the compile-time state is important for template metaprogramming (see
:ref:`designv2_property_type`), but beyond that users and the PluginPlay
framework are primarily interested in the run-time state. This is true,
regardless of whether the module implementations and property types were
declared in C++ or Python, i.e., checking whether a module/submodule satisfies
a property type and initializing the fields of a module are both done at run
time.

Needing to distinguish between the compile-time and run-time state becomes even
more important when allowing property types to be declared in Python (which can
only happen at run time). In this scenario, there is no way to create a proper
C++ ``PropertyType`` object, and the developer can only create the run-time
subset. ``PropertyTypeInfo`` is introduced to represent the run-time state of a
property type as a single object that can be used by both C++ and Python.

**************
Considerations
**************

The considerations are numbered so that discussions can refer to them. Those
marked *(v1)* are met by the first design. Those marked *(new)* are not.

PI1. Identity *(v1, changed)*
   PluginPlay needs to know whether two property types are the same, *e.g.*,
   to decide if a module can be bound to a submodule. A property type declared
   in C++ is identified by its ``TypeInfo`` (which will include the name of the
   property type). All property types declared in Python have the same C++ type,
   and thus the same ``TypeInfo``, so they must also store their name to ensure
   parity. The first design handled the C++ vs Python cases separately by
   defining a second set of functions throughout the module classes.

PI2. Usable without the C++ type *(new)*
   Module implementations, submodules, and Python know the property type only
   at run time. They need its identity, and unbound bindings for its fields,
   but not the C++ types of the fields. All of them can use one object, which
   is the same regardless of the language the property type was declared in.

PI3. Unbound fields *(new)*
   The fields are held as maps in which nothing is bound. Each call to a
   module starts from a copy of such a map, which shares the declarations (see
   B2 of :ref:`designv2_binding`), so making it only copies pointers, and the
   map can say whether anything was left unbound (see BM5 of
   :ref:`designv2_binding_map`).

PI4. Fixed once made *(new)*
   A property type's fields can not change after it is declared, so a
   ``PropertyTypeInfo`` can not be changed after it is made. It can therefore
   be shared, rather than copied, by everything which refers to the property
   type.

PI5. Python parity *(new)*
   Python can get the identity and the fields of any property type, and
   compare two property types.

PI6. Made only by its property type *(new)*
   A ``PropertyTypeInfo`` can only be made from the declaration of its
   property type. Two objects with the same identity then always have the same
   fields, so comparing identities is enough (PI1). If anyone could make one,
   an object could claim the identity of a property type while holding
   different fields.

Not required
============

- **What a property type was derived from.** Deriving is only a way to
  declare fields (see :ref:`designv2_property_type`), so a module is never run
  as a base of its property type, and ``PropertyTypeInfo`` does not record the
  base. :ref:`designv2_upcasting_property_types` would need to add this.
- **Wrapping and unwrapping.** These need the C++ types of the fields, and are
  done by ``PropertyType`` (see :ref:`designv2_property_type_class`).

****************
Existing Options
****************

- The first design identifies a property type declared in C++ by the
  ``std::type_index`` of its class, and makes its fields again whenever they
  are needed (PI4).
- The first design's ``PythonOnlyPropertyType`` is an unrelated class, with
  its own implementation of wrapping and unwrapping (PI1, PI2).
- A ``TypeInfo`` alone uniquely identifies a property type declared in C++, but
  not one declared in Python (PI1), and does not have its fields (PI2).

******
Design
******

.. code-block:: c++

   template<>
   struct ClassTraits<PropertyTypeInfo> : CommonTypes {
       using rtti_type = TypeInfo;
       using field_map = BindingMap<Field>;
   };

   class PropertyTypeInfo {
   private:
       using traits_type = ClassTraits<PropertyTypeInfo>;

   public:
       using string_type = typename traits_type::string_type;
       using rtti_type   = typename traits_type::rtti_type;
       using field_map   = typename traits_type::field_map;

       rtti_type type() const noexcept;                         // PI1
       const string_type& name() const noexcept;                 // PI1

       const field_map& inputs() const noexcept;                 // PI3
       const field_map& results() const noexcept;                // PI3

       bool operator==(const PropertyTypeInfo& rhs) const noexcept; // PI1
       bool operator!=(const PropertyTypeInfo& rhs) const noexcept;

   private:
       template<typename, typename>
       friend class PropertyType;                                // PI6
       friend std::shared_ptr<const PropertyTypeInfo>
       detail_::make_python_property_type_info(string_type name,
                                               field_map inputs,
                                               field_map results); // PI6

       PropertyTypeInfo(rtti_type type, string_type name, field_map inputs,
                        field_map results);

       rtti_type m_type_;
       string_type m_name_;
       field_map m_inputs_;
       field_map m_results_;
   };

A ``PropertyTypeInfo`` is sort of like RTTI for a property type, but it
additionally holds information regarding the inputs and outputs. The name of a
property type declared in C++ is the name of its ``TypeInfo``. Two
``PropertyTypeInfo`` objects are equal if their types and
names are; the fields do not need to be compared, since only the declaration
of the property type can make the object (PI6), and the fields can not be
modified afterwards (PI4).

The constructor is private, and throws if a field is bound (PI3). There are no
functions which change a ``PropertyTypeInfo``, and it is held as a
``std::shared_ptr<const PropertyTypeInfo>`` by the module implementations and
submodules which refer to it (PI4). Developers can not make one themselves
(PI6); only two friends can:

- ``PropertyType::info()`` makes the one for a property type declared in C++,
  from the ``TypeInfo`` of the derived class and the fields it declares (see
  :ref:`designv2_property_type_class`).
- ``detail_::make_python_property_type_info`` makes the one for a property
  type declared in Python, and is called only by ``pp.PropertyType``. It does
  not take a ``TypeInfo``; it always uses the one shared by all property types
  declared in Python, so a property type declared in Python can not claim the
  identity of one declared in C++.

Python
======

.. code-block:: python

   import pluginplay as pp

   pt = TotalEnergy()              # any property type
   pt.type()                       # a pp.TypeInfo
   pt.name()
   pt == AOEnergy()                # False

   for b in pt.inputs():           # a pp.FieldBindingMap, nothing is bound
       print(b.variable())

A property type's object answers these from its ``PropertyTypeInfo``.
``inputs`` and ``results`` return a copy of the maps of the
``PropertyTypeInfo``, so binding values in the returned copies will not affect
the property type. This is how the first design's Python interface was used
already.
