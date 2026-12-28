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

.. _designv2_parameter:

#########
Parameter
#########

Parameters are quantities that a module implementation depends on, but do not
come from the module's property type (see
:ref:`designv2_variables_and_bindings`). They are declared by the developer,
and bound by plugins, drivers, and the user. The
``Parameter`` class models the declaration of one parameter of a module
implementation. ``Parameter`` derives from ``Variable`` (see
:ref:`designv2_variable`), which holds the parameter's name, type, and
description, and adds the checks a value must pass. Of note, a ``Parameter``
holds no value. The value, including the developer's default, is held by a
``Binding<Parameter>`` (see :ref:`designv2_binding`). ``Parameter`` objects are
owned by the module implementation that needs them
(see :ref:`designv2_module_implementation`).

The first design called parameters "module-specific inputs", and declares
them, like the inputs of property types, as ``ModuleInput`` objects, with
``add_input``. Where this page describes the first design, it uses those
names.

*****************
Statement of Need
*****************

A parameter is declared by the developer, in the module's constructor, but
bound by others. The parameter's value can be bound at different stages,
potentially far from the code which reads it. With respect to parameters,
PluginPlay needs to, at run time, be able to:

- reject bad values when they are bound, rather than when the module runs; and
- tell the user what a module's parameters are, *e.g.*, when a module graph
  is inspected.

Whether a parameter is bound, and to what, is known by its ``Binding`` (see
:ref:`designv2_binding`).

**************
Considerations
**************

The considerations are numbered so that discussions can refer to them. Those
marked *(v1)* are met by the first design. Those marked *(new)* are not.

PD1. Name, type, and description *(v1)*
   A parameter has a name, a type, and a description, which are held,
   checked, and compared as for every variable (see V1 to V4 of
   :ref:`designv2_variable`). The name must also differ from those of the
   implementation's other parameters and its submodules (this is checked by
   the implementation; see :ref:`designv2_module_implementation`).

PD2. A declaration, not a binding *(new)*
   A ``Parameter`` holds no value, not even a default. A default, like every
   other binding is held by a ``Binding`` (see :ref:`designv2_binding`), namely
   the one in the module implementation (see
   :ref:`designv2_module_implementation`). The first design's ``ModuleInput``
   held both the declaration and the binding, so this is a change.

PD3. Checks *(v1)*
   A parameter may have checks, each a predicate on the parameter's value
   with a description, *e.g.*, ``"> 0"``. The first design's bounds checks,
   ``CompareTo`` and ``InRange``, are kept, and describe themselves. A check
   receives the value as ``const T&``; the first design gives it a copy.

PD4. Accepted values *(v1)*
   A parameter accepts a value if the value's type is exactly the declared
   type, after the conversions of PD5 and PD6, and the value passes every
   check. The error for a value which is not accepted names the parameter, the
   value, its type, the declared type, and the checks it failed. Only the
   declaration knows ``T`` and the checks, so it decides which values are
   accepted. When it is asked to, and what happens to the value afterwards, is
   up to the ``Binding`` (see B3 of :ref:`designv2_binding`).

PD5. Converting literals *(v1, changed)*
   If a parameter is given a literal, an attempt will be made to first convert
   it to the declared type. For example, given a string literal
   (which is of type ``const char*``), an attempt will be made to convert it to
   type ``T`` if it can be constructed from a ``const char*``. So if the
   parameter's type ``T`` is ``std::string`` the string literal would be
   converted to a ``std::string``. Similarly, an arithmetic literal, *e.g.*,
   the ``int`` ``1``, is converted to an arithmetic ``T`` if the conversion
   does not change the value: ``1`` becomes the ``double`` ``1.0``, but
   ``1.5`` does not become an ``int``, nor ``-1`` an ``unsigned``. The
   original design only considered string literals, this design generalizes
   to other literals.

PD6. Converting Python objects *(v1, changed)*
   A value given from Python arrives as a Python object, *e.g.*, setting a
   ``"Threshold"`` parameter to ``1.0e-6`` gives it a Python ``float`` (see A4
   and A7 of :ref:`designv2_any_value`). If the parameter's type ``T`` is a C++
   type, pybind11 is used to convert the Python object to a ``T``. If pybind11
   can not convert the object, *e.g.*, a ``str`` given to a ``double``
   parameter, the value is not accepted. The first design also checked that
   pybind11 could convert the object, but then kept the Python object, which
   required converting it again every time the module read the value. A Python
   module's own parameters are not converted (see PD9).

PD7. Neither optional nor transparent *(new)*
   The first design can mark any ``ModuleInput`` optional, so that a module
   is ready without it. A parameter which may be absent is declared with
   type ``std::optional<T>`` and the default ``std::nullopt``, so that the
   module's code sees, in the type, that the value may be absent, and
   PluginPlay needs no rule for it (`YAGNI`_). As for fields, the transparent
   mark is dropped (see FD5 of :ref:`designv2_field`).

PD8. Fixed after the constructor *(new)*
   A module implementation is not changed after it is constructed (see
   :ref:`designv2_module_implementation`), so neither are its declarations.
   They are built in the constructor, and are read-only afterwards. The first
   design kept the declaration and the binding in one ``ModuleInput``, meaning
   anything which could change the binding could also change the declaration.

PD9. Python parity *(v1, changed)*
   A module implemented in Python declares its parameters, their
   descriptions, defaults, and checks, from Python. Such a parameter has the
   type ``pybind11::object``, which accepts a value of any type: a Python
   module reads its parameters as Python objects, and a C++ value is
   converted when it is read. The first design does not export
   ``add_check`` to Python.

Not required
============

- **Equality.** Nothing compares declarations: two modules are compared by
  their implementations and their bindings (see :ref:`designv2_module`).
  Checks, which are functions, could not be compared anyway.
- **Serialization.** As for ``AnyValue``.
- **Other conversions.** PD5 and PD6 convert only literals and Python objects.
  A value of any other type must already have the declared type, *e.g.*, a
  ``std::string_view`` is not converted to a ``std::string``, nor an object of
  a derived class to its base class, and the error names both types. Accepting
  every implicit conversion requires a registry of conversions between pairs
  of types. No such need has been seen (`YAGNI`_). Since PD5 converts C strings,
  the code which wraps a user's value for an overlay (see
  :ref:`designv2_overlay`) needs no special case for them, unlike the first
  design's ``ModuleInput::change``.

****************
Existing Options
****************

- The first design's ``ModuleInput`` holds a declaration and a binding
  together, so its declaration can be changed with its binding (PD8). It
  converts only C strings (PD5), keeps bound Python objects unconverted
  (PD6), and has the optional and transparent marks (PD7). It is a PIMPL
  class, for no reason the `PIMPL idiom`_ page names.
- Program-option libraries, *e.g.*, Boost.Program_options, declare named,
  typed, described options with defaults and validation, but parse values
  from text, and know nothing of ``AnyValue`` or Python.

``Parameter`` keeps ``ModuleInput``'s interface for declaring a parameter,
*i.e.*, ``set_description``, ``add_check``, and ``check_descriptions``.
``Binding`` keeps the part which concerns the value (see
:ref:`designv2_binding`).

******
Design
******

``Parameter`` is a value class, derived from ``Variable``, which holds its
name, type, and description (PD1). An implementation holds parameters of many
types, so ``Parameter`` is not a template. What depends on the parameter's C++
type ``T`` is the conversion of a value to ``T`` (PD5, PD6), which is made by
``make_parameter<T>``.

.. code-block:: c++

   template<>
   struct ClassTraits<Parameter> : ClassTraits<Variable> {
       using value_type       = AnyValue;
       using check_type       = std::function<bool(const value_type&)>;
       using convert_type     = std::function<value_type(value_type)>;
       using description_list = std::vector<string_type>;
   };

   class Parameter : public Variable {
   private:
       using traits_type = ClassTraits<Parameter>;

   public:
       using string_type      = typename traits_type::string_type;
       using rtti_type        = typename traits_type::rtti_type; // TypeInfo
       using value_type       = typename traits_type::value_type;
       using check_type       = typename traits_type::check_type;
       using convert_type     = typename traits_type::convert_type;
       using description_list = typename traits_type::description_list;

       // name(), type(), and description() are inherited (PD1)

       description_list check_descriptions() const;       // PD3, in order

       bool is_valid(const value_type& value) const;      // PD4
       value_type validate(value_type value) const;       // PD4, throws

       Parameter& set_description(string_type desc);      // PD1
       Parameter& add_check(check_type check, string_type desc); // PD3

   protected:
       void print_(std::ostream& os) const override; // Adds PD3

   private:
       template<typename T>
       friend Parameter make_parameter(string_type name);

       Parameter(string_type name, rtti_type type, convert_type convert);

       std::vector<std::pair<string_type, check_type>> m_checks_;
       convert_type m_convert_;                           // PD5, PD6
   };

   template<typename T>
   Parameter make_parameter(typename Parameter::string_type name);

``Parameter``'s constructor is private, so a ``Parameter`` is only made by
``make_parameter<T>``, which knows ``T``. ``make_parameter<T>`` throws if
``name`` breaks V1 of :ref:`designv2_variable`, and rejects references and
pointers with a ``static_assert``. It stores ``make_type_info<T>()`` and the
conversion(s) of PD5 and PD6, but only the ones valid for ``T``.

Each conversion takes a type-erased value, ``value``, and only triggers if
``value``'s ``TypeInfo`` matches the appropriate literal type (e.g., for
converting to ``std::string`` the value's type should match ``const char*``).
The conversion returns ``make_any_value<T>(...)`` applied to the converted
value. Arithmetic conversions additionally check that converting the result
back to the original value gives the original value, including sign. For ``T``
equal to ``pybind11::object``, no conversions or type checks occur (PD9).

``validate`` converts the value, checks its type, applies the checks, and
returns the value to bind (either the input value or the converted value). The
``AnyValue`` returned by ``validate`` always owns its value: if
``validate`` is given one which refers to an object, it returns a copy. This is
what ``Binding`` requires of a declaration (see :ref:`designv2_binding`).
``is_valid`` says, without throwing, whether ``validate`` would succeed.
``print_`` adds the descriptions of the checks to what ``Variable`` prints (see
V8 of :ref:`designv2_variable`).

The two setters are for the developer, while the module is constructed. The
module implementation and the bindings hold a parameter as a
``std::shared_ptr<const Parameter>``, so it can not be changed afterwards (PD8).

Declaring a Parameter
=====================

A developer declares a parameter in the module's constructor with the module
implementation's ``add_parameter<T>(name)``. The first design's way of
declaring a module-specific input still works, with ``add_input`` renamed:

.. code-block:: c++

   add_parameter<double>("Threshold")
     .set_description("Integrals smaller than this are neglected")
     .set_default(1.0E-16)
     .add_check(pluginplay::bounds_checking::GreaterThan<double>(0.0));

The description and the check are part of the declaration, but the default is
a binding (PD2). ``add_parameter<T>`` therefore returns a small object which
writes the first two to the ``Parameter``, and the default to the module
implementation's ``Binding``. This object is an implementation detail of the
module implementation, and is designed with it (see `Further
Considerations`_).

``ClassTraits<Parameter>`` derives from ``ClassTraits<Variable>`` and adds the
types ``Parameter`` uses for values, checks, and conversions.

Python
======

.. code-block:: python

   import pluginplay as pp

   class MyModule(pp.ModuleBase):
       def __init__(self):
           pp.ModuleBase.__init__(self)
           self.satisfies_property_type(...)
           self.add_parameter("Threshold") \
               .set_description("Integrals smaller than this are neglected") \
               .set_default(1.0e-16) \
               .add_check(lambda x: x > 0.0, "> 0")

   for b in module.parameters():   # the bindings, for any module
       p = b.variable()            # the pp.Parameter, read-only
       p.name(), p.type(), p.description()
       p.check_descriptions()
       p.is_valid(pp.make_any_value(1.0))

In Python, ``add_parameter`` takes only the name, and declares a
``pybind11::object`` parameter (PD9). ``add_check`` takes a Python callable
and a description. ``pp.Parameter`` derives from
``pp.Variable``.

**********************
Further Considerations
**********************

- **The object returned by** ``add_parameter``. It knows ``T``, which
  ``Parameter`` does not, so it can offer what depends on ``T``:

  .. code-block:: c++

     namespace detail_ {

     template<typename T>
     class ParameterBuilder {
     public:
         using string_type      = typename Parameter::string_type;
         using typed_check_type = std::function<bool(const T&)>;

         ParameterBuilder& set_description(string_type desc);
         ParameterBuilder& set_default(T value);
         ParameterBuilder& add_check(typed_check_type check,
                                     string_type desc);
         template<typename U>
         ParameterBuilder& add_check(bounds_checking::CompareTo<T, U> check,
                                     string_type desc = "");
         ParameterBuilder& add_check(bounds_checking::InRange<T> check,
                                     string_type desc = "");
     };

     } // namespace detail_

  Since ``set_default`` takes a ``T``, a default which can not be converted to
  the declared type is a compile error. ``set_default`` binds the value with
  ``Binding::change``, so a default is validated like any other value (see B3
  of :ref:`designv2_binding`).
  A check added after the default is run on the default, so the order of the
  two does not matter. A typed check is stored as a ``check_type`` which calls
  it with ``any_cast<const T&>``. Users never name this class, only call its
  member functions, so it is in ``detail_`` and has no ``ClassTraits``
  specialization. Its design is completed with the module implementation (see
  :ref:`designv2_module_implementation`).

- **The first design's** ``add_input``. ``add_parameter`` is a member of the
  second design's module implementation, so the first design's ``add_input``
  is unchanged. The new name is the second design's term, and marks that a
  module declares parameters, not the inputs of its property type (FD6 of
  :ref:`designv2_field`).

.. _YAGNI: https://nwchemex.github.io/author/principles/yagni/
.. _PIMPL idiom: https://nwchemex.github.io/author/idioms/pimpl/
