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

.. _designv2_submodule:

#########
Submodule
#########

A submodule is a place in the body of a module where it calls another module
(see :ref:`designv2_variables_and_bindings`). Its interface is defined by the
property type it must satisfy, and bound by the developer's default, plugins,
drivers, and the user. The ``Submodule`` class models the declaration of one
submodule of a module implementation. ``Submodule`` derives from ``Variable``
(see :ref:`designv2_variable`), which holds the submodule's name, type, and
description, and adds the property type. Like ``Parameter`` (see
:ref:`designv2_parameter`), a ``Submodule`` holds no value. The module bound to
it is held by a ``Binding<Submodule>`` (see :ref:`designv2_binding`).

The first design calls a submodule's declaration and binding together a
"submodule request", and models them with one class, ``SubmoduleRequest``.

*****************
Statement of Need
*****************

A submodule is declared by the developer, in the calling module's constructor,
but bound by others, possibly long after the module was constructed, and
possibly to a module of another plugin. With respect to submodules,
PluginPlay needs to, at run time, be able to:

- reject a module which does not satisfy the submodule's property type when
  it is bound, rather than when the module calls it; and
- tell the user what a module's submodules are, and which property type each
  needs, *e.g.*, when a module graph is inspected.

Whether a submodule is bound, and to what, is known by its ``Binding`` (see
:ref:`designv2_binding`). How the module's code calls the module bound to a
submodule is designed separately (see `Not required`_).

**************
Considerations
**************

The considerations are numbered so that discussions can refer to them. Those
marked *(v1)* are met by the first design. Those marked *(new)* are not.

SM1. Name, type, and description *(v1)*
   A submodule has a name, a type, and a description, which are held,
   checked, and compared as for every variable (see V1 to V4 of
   :ref:`designv2_variable`). Its type is the ``TypeInfo`` of its property
   type (see V2 of :ref:`designv2_variable`). The name must also differ from
   those of the implementation's other submodules and its parameters (this is
   checked by the implementation; see :ref:`designv2_module_implementation`).

SM2. Declared with a property type *(v1, changed)*
   The property type of a submodule is provided when the submodule is declared.
   The submodule holds that property type's ``PropertyTypeInfo`` (see
   :ref:`designv2_property_type_info`), which is also shared with every other
   holder (see PI4 of :ref:`designv2_property_type_info`). The property type can
   not be changed. This deviates from the first design, which could make a
   request without a property type, set it later, and set it again.

SM3. A declaration, not a binding *(new)*
   A ``Submodule`` holds no module, not even a default. The module bound to
   the submodule is held by a ``Binding<Submodule>``, so that two bindings of
   the same submodule share one declaration (see B2 of :ref:`designv2_binding`).
   The first design's ``SubmoduleRequest`` held both the declaration and the
   binding, which made it hard to track differences in the binding vs the
   declaration.

SM4. Accepted modules *(v1, changed)*
   A module can be bound to a submodule if the module satisfies the submodule's
   property type, *i.e.*, if their ``PropertyTypeInfo`` objects are equal
   (see PI1 of :ref:`designv2_property_type_info`). Nothing is converted: a
   module which satisfies another property type must be wrapped by an adapter
   first, *e.g.*, byan overlay (see :ref:`designv2_overlay`). Only the
   declaration knows the property type, so it must decide whether a module can
   be accepted.

SM5. Bound to a module *(new)*
   The value of a submodule binding is a module (see B10 and B13 of
   :ref:`designv2_binding`). A module is an immutable value (see
   :ref:`designv2_module`), so a module bound to a submodule can not be
   changed through the binding, and bindings which share it can not see one
   another's changes. The first design held a ``std::shared_ptr<Module>``,
   and returned the module as a ``Module&``, through which any holder of the
   request could change a module that other requests shared.

SM6. Fixed after the constructor *(new)*
   As for parameters (see PD8 of :ref:`designv2_parameter`), a submodule is
   declared in the constructor of the module implementation, and its
   declaration is read-only afterwards.

SM7. Python parity *(v1, changed)*
   A module implemented in Python declares its submodules, and their
   descriptions, from Python, with property types declared in C++ or in
   Python. Python can read the declaration of any submodule, including its
   property type.

Not required
============

- **Calling the module.** A module's code calls the module bound to a
  submodule through its ``Binding<Submodule>``, whose ``run_as`` calls the
  module (see :ref:`designv2_binding`). The first design included this
  operation in ``SubmoduleRequest::run_as``.
- **Defaults.** A default submodule binding names a module by its key in the
  module manager, which is looked up when a module graph is resolved (see
  :ref:`designv2_module_implementation`). No module exists when the
  submodule is declared, so the default is not a binding, and is kept by the
  module implementation (see `Further Considerations`_).
- **Optional submodules.** A module is ready only if all of its submodules
  are bound (see :ref:`designv2_variables_and_bindings`). The first design
  has no optional submodules either, and no need for them has been seen
  (`YAGNI`_).
- **Whether the bound module is ready.** A module may be bound before its own
  submodules are. Whether every module below a module is ready is checked
  when the module graph is resolved (see :ref:`designv2_module_graph`).
- **Equality.** As for parameters, nothing compares declarations (see
  :ref:`designv2_parameter`). Bindings compare modules (see B9 of
  :ref:`designv2_binding`).
- **Memoization and locking.** The first design's ``uuid``,
  ``submod_uuids``, and ``lock`` serve memoization and mutable modules.
  Memoization is out of scope (see :ref:`designv2_statement_of_need`), and
  modules are immutable.
- **Serialization.** As for ``AnyValue``.

****************
Existing Options
****************

- The first design's ``SubmoduleRequest`` holds a declaration and a binding
  together (SM3). Its property type is optional and can be changed (SM2), it
  returns the bound module as a ``Module&`` (SM5), and its equality compares
  descriptions. It is a PIMPL class, for no reason the `PIMPL idiom`_ page
  names.
- The first design's ``DriverSubmodule``, which ``DriverBase::add_submodule``
  returns, adds a default, given as a module key, for drivers only.

``Submodule`` keeps the interface which code outside PluginPlay uses to
declare a submodule, *i.e.*, ``add_submodule<T>(name)`` and
``set_description``. The first design's ``has_type``, ``set_type``,
``satisfies_property_type``, ``has_description``, ``has_name``,
``get_name``, ``uuid``, ``submod_uuids``, and ``lock`` are not used outside
PluginPlay, and are dropped (SM2, V3 of :ref:`designv2_variable`, and `Not
required`_). ``run_as`` and ``value`` are used, and are kept by
``Binding<Submodule>`` (see :ref:`designv2_binding`).

******
Design
******

``Submodule`` is a value class, derived from ``Variable``, which holds its
name, type, and description (SM1), and the ``PropertyTypeInfo`` of its
property type (SM2). Its data members are ordinary private members: there is
no reason for PIMPL.

.. code-block:: c++

   template<>
   struct ClassTraits<Submodule> : ClassTraits<Variable> {
       using value_type     = Module;
       using info_type      = PropertyTypeInfo;
       using const_info_ptr = std::shared_ptr<const info_type>;
   };

   class Submodule : public Variable {
   private:
       using traits_type = ClassTraits<Submodule>;

   public:
       using string_type    = typename traits_type::string_type;
       using rtti_type      = typename traits_type::rtti_type; // TypeInfo
       using value_type     = typename traits_type::value_type;
       using info_type      = typename traits_type::info_type;
       using const_info_ptr = typename traits_type::const_info_ptr;

       // name(), type(), and description() are inherited (SM1)

       const info_type& property_type() const noexcept;           // SM2

       bool is_valid(const value_type& module) const;             // SM4
       value_type validate(value_type module) const;              // SM4

       Submodule& set_description(string_type desc);              // SM1

   protected:
       void print_(std::ostream& os) const override;              // SM1

   private:
       template<typename PT>
       friend Submodule make_submodule(string_type name);
       friend Submodule detail_::make_python_submodule(string_type name,
                                                       const_info_ptr pt);

       Submodule(string_type name, const_info_ptr property_type); // SM1, SM2

       const_info_ptr m_property_type_;                           // never null
   };

   template<typename PT>
   Submodule make_submodule(typename Submodule::string_type name);

As for ``Parameter``, the constructor is private, so there is one way to
make a ``Submodule`` from each language:

- ``make_submodule<PT>(name)`` makes it from ``PT::info()`` (see
  :ref:`designv2_property_type_class`), so ``PT`` must be a property type
  declared in C++. It parallels ``make_parameter<T>``.
- ``detail_::make_python_submodule(name, pt)`` makes it from the
  ``PropertyTypeInfo`` of a property type declared in Python, and is called
  only by the Python ``add_submodule``. It parallels
  ``detail_::make_python_property_type_info`` (see PI6 of
  :ref:`designv2_property_type_info`).

The constructor throws if ``name`` breaks V1 of :ref:`designv2_variable`, or
if ``property_type`` is null, and passes ``property_type->type()`` to
``Variable`` as the type.

``validate`` returns the module it is given if the module's property type is
equal to the submodule's, and throws the error of SM4 otherwise. ``is_valid``
says, without throwing, whether ``validate`` would succeed. This requires
``Module`` to give its ``PropertyTypeInfo``, which is designed with it (see
:ref:`designv2_module`).

What ``Variable`` prints (see V8 of :ref:`designv2_variable`) includes the
name of the type, which for a property type declared in C++ is the name of
the property type:

.. code-block:: text

   Property-type-name (input-type): Description

All property types declared in Python share one type, so for those
``print_`` adds the name of the property type, in brackets, as ``Parameter``
adds its checks.

``set_description`` is for the developer, while the module is constructed.
The module implementation and the bindings hold a submodule as a
``std::shared_ptr<const Submodule>``, so it can not be changed afterwards
(SM6).

``Binding<Submodule>`` holds the module as a ``std::shared_ptr<Module>``, so
copies of the binding share the module. How ``Binding`` makes and copies a
module, rather than an ``AnyValue``, is designed with ``Binding`` (see B13 of
:ref:`designv2_binding`).

Declaring a Submodule
=====================

A developer declares a submodule in the module's constructor with the module
implementation's ``add_submodule<T>(name)``, as in the first design:

.. code-block:: c++

   add_submodule<simde::FockOperator>("Fock builder")
     .set_description("Builds the Fock operator");

``add_submodule<T>`` makes the ``Submodule`` with ``make_submodule<T>``.

``ClassTraits<Submodule>`` derives from ``ClassTraits<Variable>`` and adds the
type of the value, a ``Module``, and the types used for the property type.

Python
======

.. code-block:: python

   import pluginplay as pp

   class MyModule(pp.ModuleBase):
       def __init__(self):
           pp.ModuleBase.__init__(self)
           self.satisfies_property_type(TotalEnergy())
           self.add_submodule(FockOperator(), "Fock builder") \
               .set_description("Builds the Fock operator")

   for b in module.submods():      # the bindings, for any module
       s = b.variable()            # the pp.Submodule, read-only
       s.name(), s.type(), s.description()
       s.property_type() == FockOperator()  # True
       b.value()                   # the pp.Module bound to it

In Python, ``add_submodule`` takes an object of the property type, as in the
first design, which may have been declared in C++ or in Python (see
:ref:`designv2_property_type_class`). It makes the ``Submodule`` with
``detail_::make_python_submodule`` and the object's ``PropertyTypeInfo``.
``property_type`` returns the ``PropertyTypeInfo``, exported as
``pp.PropertyTypeInfo``, which has the same functions as a property type's
object, and compares equal to the objects of its property type.
``pp.Submodule`` derives from ``pp.Variable``, and the binding is exported as
``pp.SubmoduleBinding``.

**********************
Further Considerations
**********************

- **The object returned by** ``add_submodule``. The description is part of
  the declaration, but the default is the key of a module in the module
  manager (see `Not required`_), which the module implementation keeps. As
  for ``add_parameter`` (see the Further Considerations of
  :ref:`designv2_parameter`), ``add_submodule<T>`` therefore returns a small
  object in ``detail_``, which writes the description to the ``Submodule``,
  and the default to the module implementation:

  .. code-block:: c++

     add_submodule<simde::FockOperator>("Fock builder")
       .set_description("Builds the Fock operator")
       .set_default("Restricted Fock Op");

  In the first design only drivers have ``set_default``. In the second, every
  module implementation may name a default submodule (see
  :ref:`designv2_module_implementation`). This object is designed with the
  module implementation.

.. _YAGNI: https://nwchemex.github.io/author/principles/yagni/
.. _PIMPL idiom: https://nwchemex.github.io/author/idioms/pimpl/
