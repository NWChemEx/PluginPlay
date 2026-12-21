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

.. _designv2_property_type_class:

############
PropertyType
############

A property type is an interface: the inputs a caller must bind, and the results
a module promises to bind (see :ref:`designv2_property_type`). Property types
are meant to be codification of domain standardized interfaces. Ideally,
within a domain, if two modules satisfy the same property type, they can be used
interchangeably. This page designs the code for declaring property types, and
for using them. In C++, a developer declares a property type by deriving a class
from ``PropertyType``. The resulting class is used by:

- callers, to go from C++ objects to input bindings, and from result bindings
  to C++ objects; and
- modules, to do the reverse.

Going from objects to bindings is called *wrapping*, and going from bindings
to objects *unwrapping*. The declarations, without the C++ types, are also
available as an object, a ``PropertyTypeInfo``, for the parts of PluginPlay
which only know at run time which property type they are working with.

*****************
Statement of Need
*****************

All modules have the same C++ interface: they take a ``BindingMap<Field>``
with their inputs, and return one with their results (see
:ref:`designv2_binding_map`). This is what allows modules to be written and
connected without PluginPlay knowing the types involved. While useful as a
general interface, such an interface is not user-friendly for users or module
developers because:

- field names can be misspelled,
- inputs can be forgotten,
- the wrong types used, and
- errors are only noticed when the module runs.

By contrast, a traditional position-dependent interface, *e.g.*,
``double (int, double, std::string)``, avoids these problems by taking the
right number of arguments, in the right order, and with the right types. The
goal of a property type is automate the process of going from a position-
dependent interface to a binding-based one, and vice versa.

**************
Considerations
**************

The considerations are numbered so that discussions can refer to them. Those
marked *(v1)* are met by the first design. Those marked *(new)* are not.

PT1. Easy to declare *(v1)*
   Developers of property types know which inputs and results they need, but
   are not expected to know template meta-programming. Declaring a property
   type only requires listing the fields. The first design's macros,
   ``declare_input``, ``declare_result``, and ``add_field``, are kept, so
   existing declarations rarely have to be changed.

PT2. Declared once *(new)*
   A property type's fields are the same for every call (see FD6 of
   :ref:`designv2_field`), so they are made once, when they are first needed,
   and can not be changed afterwards. The first design makes them again each
   time something is wrapped or unwrapped.

PT3. Every field is bound *(v1, changed)*
   A caller provides every input, and a module every result (see FD1 of
   :ref:`designv2_field`), in the order they were declared. The wrong number
   of arguments is a compile error. In the first design, too many arguments
   was a compile error, but too few arguments silently left the last fields
   unbound.

PT4. Converting arguments *(v1, changed)*
   An argument is converted to the type of its field if C++ would convert it
   when calling a function, *e.g.*, an ``int`` may be passed for a ``double``,
   and a string literal for a ``std::string``. If it can not be converted, it
   is a compile error, which says which argument is wrong. This is the only
   place where C++ values are converted (see A6 of
   :ref:`designv2_any_value`).

   Converting creates a new object, which the binding must own, even if the
   input is declared as ``const T&``.

PT5. Wrapping does not copy inputs *(v1, changed)*
   An input declared as ``const T&`` is not copied on its way to the module. The
   first design's ``wrap_inputs`` returns a copy of the map it is given, and
   copying a map copies the objects it refers to (see BM6 of
   :ref:`designv2_binding_map`).

PT6. Wrapping without a map *(new)*
   The fields a module binds are always those of its property type, and so are
   the fields a caller binds, so wrapping starts from the property type's
   unbound map, and the developer does not have to pass one in. The first
   design requires the map, *e.g.*, ``wrap_results(rv, energy)``. That form is
   kept, so that existing code still compiles.

PT7. Unwrapping inputs *(v1)*
   A module gets each input as the type it was declared with. An input declared
   as ``const T&`` is a reference to the caller's object, and an input declared
   as ``T`` is the module's own copy. The references are only guaranteed to be
   valid for as long as the map is, so unwrapping a temporary map is a compile
   error.

PT8. Unwrapping results *(new)*
   Results are moved out of the map if possible, so that a result a module
   moves into the map is not copied on its way to the caller (see B8 of
   :ref:`designv2_binding`). The first design copied every result.

PT9. Building on other property types *(v1, changed)*
   A property type can start from the fields of another property type, either by
   deriving from one, or by adding to their ``inputs`` and ``results``. The
   latter also works if the other property type is a template parameter, *e.g.*,
   ``Derivative<PT, ...>``. The fields of the other property type are not
   changed by this.

   - A derived property type has the fields it adds first, followed by those of
     its base, as in the first design. Adding to the ``inputs`` or ``results``
     of another property type instead puts the added fields last.
   - The descriptions of the fields are kept. The first design lost those of
     the base's fields.
   - Declaring two fields whose names differ only by case is an error. The
     first design ignored the second field when the property type is used.

PT10. Identity *(v1, changed)*
   PluginPlay needs to know whether two property types are the same, *e.g.*, to
   decide if a module can be bound to a submodule. A property type declared in
   C++ is identified by its ``TypeInfo``. All property types declared in
   Python have the same C++ type, and thus the same ``TypeInfo``, so they are
   identified by their name as well. The first design handled these separately,
   which required a second set of functions throughout the module classes.

PT11. Usable without the C++ type *(new)*
   Module implementations, submodules, and Python know the property type only at
   run time. They need its identity, and unbound bindings for its fields, but
   not the C++ types of the fields. All of them can use one object, which is
   the same regardless of the language the property type was declared in.

PT12. Python parity *(v1, changed)*
   From Python, one can wrap and unwrap with any property type, inspect its
   fields, and declare new property types. Declaring one looks like declaring
   one in C++.

PT13. Checking arguments from Python *(v1)*
   Python has no compiler to find mistakes, so wrapping throws if there are too
   few or too many arguments, or if an argument can not be converted to the
   type of its field. The error is then reported by the call which made the
   mistake, and not by the module. The argument is only checked. What is bound
   is the Python object, so that a module written in Python gets the same object
   back, and a module written in C++ converts it when the input is unwrapped
   (see A7 of :ref:`designv2_any_value`). A field declared in Python accepts any
   object.

Not required
============

- **Default values and optional inputs.** See FD1 of :ref:`designv2_field`.
- **Running a module as a base of its property type.** Deriving is only a way
  to declare fields (see :ref:`designv2_property_type`), so
  ``PropertyTypeInfo`` does not say what a property type was derived from.
  :ref:`designv2_upcasting_property_types` would need to add this.
- **Property types declared in Python, from C++.** C++ code can not name them,
  so it can not wrap or unwrap with them. PluginPlay itself only needs PT11.

****************
Existing Options
****************

- The first design's ``PropertyType`` meets PT1, and is the starting point of
  this design. Its ``FieldTuple`` holds the names and C++ types of the fields
  along with a ``ModuleInput`` or ``ModuleResult`` for each.
- The first design's ``PythonOnlyPropertyType`` is an unrelated class, with its
  own implementation of wrapping and unwrapping (PT10, PT11).
- A C++ function type, *e.g.*, ``Tensor(const ChemicalSystem&)``, declares
  types and their order, but has no names or descriptions. Those are needed to
  inspect modules, and to report errors.

******
Design
******

Declaring a Property Type
=========================

.. code-block:: c++

   DECLARE_PROPERTY_TYPE(TotalEnergy);

   PROPERTY_TYPE_INPUTS(TotalEnergy) {
       using input_type = const ChemicalSystem&;
       auto rv = pluginplay::declare_input().add_field<input_type>("System");
       rv["System"].set_description("The system to compute the energy of");
       return rv;
   }

   PROPERTY_TYPE_RESULTS(TotalEnergy) {
       return pluginplay::declare_result().add_field<double>("Energy");
   }

As in the first design, the first macro declares a class which derives from
``PropertyType``, and the other two define its member functions ``inputs_``
and ``results_``. The macros for derived and templated property types are kept
too. ``pluginplay::declare_input`` and ``pluginplay::declare_result`` return an
empty ``detail_::FieldTuple``, which has the following interface:

.. code-block:: c++

   template<typename T>
   auto add_field(string_type name) const;     // has one more field

   Field& operator[](const string_type& name); // to set a description
   Field& at(const string_type& name);

   auto begin() const;                         // iterates over the Fields
   auto end() const;

   template<typename OtherFields>
   auto operator+(const OtherFields& rhs) const; // the fields of both (PT9)

A ``FieldTuple`` is a ``std::vector<Field>`` whose template parameters are
the C++ types of the fields. ``add_field`` uses ``make_input_field`` or
``make_result_field`` (see :ref:`designv2_field`), depending on which of the
two functions the ``FieldTuple`` came from. Both ``add_field`` and
``operator+`` throw if a name is already taken. Developers never name the type
of a ``FieldTuple``, so it is an implementation detail.

Differences to the first design are that ``add_field`` does not accept a
default value, and that iterating gives ``Field`` objects, not pairs of a name
and a field (as for ``BindingMap``).

PropertyType
============

.. code-block:: c++

   template<typename DerivedType, typename BaseType>
   struct ClassTraits<PropertyType<DerivedType, BaseType>> : CommonTypes {
       using base_type      = BaseType;
       using input_map      = BindingMap<Field>;
       using result_map     = BindingMap<Field>;
       using const_info_ptr = std::shared_ptr<const PropertyTypeInfo>;
   };

   template<typename DerivedType, typename BaseType = detail_::NoBase>
   class PropertyType {
   private:
       using traits_type =
         ClassTraits<PropertyType<DerivedType, BaseType>>;

   public:
       using input_map      = typename traits_type::input_map;
       using result_map     = typename traits_type::result_map;
       using const_info_ptr = typename traits_type::const_info_ptr;

       static const auto& inputs();                          // PT2, PT9
       static const auto& results();
       static const const_info_ptr& info();                  // PT11

       template<typename... Args>
       static input_map wrap_inputs(Args&&... args);         // PT6
       template<typename... Args>
       static input_map& wrap_inputs(input_map& map, Args&&... args);
       template<typename... Args>
       static input_map wrap_inputs(input_map&& map, Args&&... args);

       static auto unwrap_inputs(const input_map& map);      // PT7
       static auto unwrap_inputs(input_map&& map) = delete;

       template<typename... Args>
       static result_map wrap_results(Args&&... args);       // PT6
       template<typename... Args>
       static result_map& wrap_results(result_map& map, Args&&... args);
       template<typename... Args>
       static result_map wrap_results(result_map&& map, Args&&... args);

       static auto unwrap_results(const result_map& map);    // copies
       static auto unwrap_results(result_map&& map);         // PT8, moves
   };

``PropertyType`` uses the `curiously recurring template pattern`_, so that it
can call the ``inputs_`` and ``results_`` of the derived class, whose return
types depend on the fields. All functions are static, since a property type has
no state.

``inputs``, ``results``, and ``info`` each return a static local variable,
initialized on first use (PT2). C++ guarantees that this is thread-safe. If
several libraries use a property type, each may end up with its own copy of
the variables. This is harmless, since property types are compared by value
(PT10), and bindings are looked up by name.

Wrapping binds each argument to the field with the same position. How the
argument is passed to the binding's ``change`` depends on its type:

- a ``T``, or an lvalue of a class derived from ``T``, is forwarded, so the
  binding decides whether to refer to, copy, or move it (see B4 of
  :ref:`designv2_binding`);
- anything else is converted to a new ``T``, which is moved into the binding
  (PT4).

The ``wrap`` functions which take only the arguments start from a copy of the
unbound map of ``info()`` (PT6), which only copies pointers (see
``PropertyTypeInfo`` below). Those which also take a map change it, and, if
given an lvalue, return a reference to it without copying it (PT5). If the
first field of a property type is itself a ``BindingMap<Field>``, C++ picks
the second form, so the map has to be passed.

Unwrapping returns a ``std::tuple`` with the declared types, including any
references. The tuple is empty if there are no fields. The most common use is
with structured bindings:

.. code-block:: c++

   // In a module which satisfies TotalEnergy
   const auto& [system] = TotalEnergy::unwrap_inputs(inputs);
   return TotalEnergy::wrap_results(compute_energy(system));

   // In a caller, which usually leaves this to run_as
   auto inputs   = TotalEnergy::wrap_inputs(system);
   auto [energy] = TotalEnergy::unwrap_results(module.run(inputs));

PropertyTypeInfo
================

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

       PropertyTypeInfo(rtti_type type, string_type name, field_map inputs,
                        field_map results);

       rtti_type type() const noexcept;                          // PT10
       const string_type& name() const noexcept;                 // PT10

       const field_map& inputs() const noexcept;                 // unbound
       const field_map& results() const noexcept;                // unbound

       bool operator==(const PropertyTypeInfo& rhs) const noexcept; // PT10
       bool operator!=(const PropertyTypeInfo& rhs) const noexcept;

   private:
       rtti_type m_type_;
       string_type m_name_;
       field_map m_inputs_;
       field_map m_results_;
   };

A ``PropertyTypeInfo`` is sort of like RTTI for a property type, but it
additionally holds information regarding the inputs and outputs. The name of a
property type declared in C++ is the name of its ``TypeInfo``. Two
``PropertyTypeInfo`` objects are equal if their types and
names are; the fields do not need to be compared, since they are tied to the
C++ type of the property type and can not be modified after the declaration.

The fields are held as maps in which nothing is bound. Each call to a module
starts from a copy of such a map. The copy shares the declarations (see B2 of
:ref:`designv2_binding`), so making it only copies pointers, and the map can
say whether anything was left unbound (see BM5 of
:ref:`designv2_binding_map`). The constructor throws if a field is bound.

Python
======

.. code-block:: python

   import pluginplay as pp

   pt = TotalEnergy()              # declared in C++
   pt.type()                       # a pp.TypeInfo
   pt.name()
   pt == AOEnergy()                # False

   inputs = pt.wrap_inputs(system)
   (system,) = pt.unwrap_inputs(inputs)

   for b in pt.inputs():           # a pp.FieldBindingMap, nothing is bound
       print(b.variable())

The functions for results are analogous. ``inputs`` and ``results`` return a
copy of the maps of the ``PropertyTypeInfo``, so binding values in the returned
copies will not affect the property type. This is how the first design's Python
interface was used already. As in C++, a map may be passed before the arguments,
*e.g.*, ``pt.wrap_inputs(pt.inputs(), system)``. Python tells the two forms
apart by the number of arguments.

A C++ property type is exported to Python via the first design's
``EXPORT_PROPERTY_TYPE`` macro. Property types in Python are primarily powered
by the ``PropertyTypeInfo`` class, except for the check mentioned in PT13. Thus
the macro couples the check to a ``PropertyTypeInfo``. The check asks pybind11
whether it can load the object as a ``T``, which does not copy objects of
exported classes. pybind11 loads ``None`` as a null pointer, so ``None`` has to
be rejected separately.

Property types are declared in Python in the same way as in C++, by deriving
from ``pp.PropertyType`` and defining ``inputs_`` and ``results_``:

.. code-block:: python

   class QCSchemaAPI(pp.PropertyType):
       def inputs_(self):
           rv = pp.declare_input().add_field("Atomic Input")
           rv["Atomic Input"].set_description("What to run")
           return rv

       def results_(self):
           return pp.declare_result().add_field("Atomic Result")

   class MyAPI(QCSchemaAPI):  # a derived property type
       def inputs_(self):
           return pp.declare_input().add_field("Extra")

``pp.declare_input`` and ``pp.declare_result`` return an object with the same
interface as ``detail_::FieldTuple``, except that ``add_field`` takes only the
name (see FD7 of :ref:`designv2_field`). Its class is not part of the API.

``pp.PropertyType`` calls ``inputs_`` and ``results_`` once per class, on first
use, and keeps the ``PropertyTypeInfo`` made from them, so the fields can not
be changed afterwards (PT2). The name is that of the class. A derived property
type gets its fields as in C++ (PT9): those its class adds, followed by those
of its base. A class which does not define ``inputs_`` or ``results_`` adds no
inputs or results, and a property type has at most one base. The base must be
declared in Python, since C++ classes do not have ``inputs_`` and
``results_``. Instances of the class are used in the same way as those of a
property type which was declared in C++.

This breaks the first design's ``pp.PythonOnlyPropertyType``, which is
replaced by ``pp.PropertyType``. Its fields are declared in the constructor,
the name is passed to it, and ``input_order`` and ``result_order`` are
dropped, because the maps are in order. In NWChemEx, only FriendZone's
``QCSchemaAPI`` and PluginPlay's tests declare property types in Python.

**********************
Further Considerations
**********************

- **Names of property types declared in Python.** Two unrelated property types
  with the same name are considered the same (PT10). If this happens in
  practice, the name of the Python module defining the class can be added to
  the name.
- **Narrowing conversions.** PT4 allows a ``double`` to be passed for an
  ``int``, as calling a C++ function does. Compilers warn about this only if
  asked to. ``Parameter`` rejects such values if they change (see PD5 of
  :ref:`designv2_parameter`), because parameters are often bound by users. If
  this proves to be a source of errors, wrapping can do the same.

.. _curiously recurring template pattern: https://nwchemex.github.io/author/idioms/crtp/
