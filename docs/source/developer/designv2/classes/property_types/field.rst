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

.. _designv2_field:

#####
Field
#####

In PluginPlay, inputs and results of a property type are collectively called
*fields* (see :ref:`designv2_variables_and_bindings`). The ``Field`` class is
the code abstraction which models use to define inputs and results. Of note, a
``Field`` object holds the declaration of the field, not its value. The two
together are a ``Binding<Field>`` (see :ref:`designv2_binding`). ``Field``
derives from ``Variable`` (see :ref:`designv2_variable`), which holds the
field's name, type, and description, and adds how the field is passed (e.g., by
value or const reference). ``Field`` objects are owned by property type objects
(see :ref:`designv2_property_type_class`).

The first PluginPlay design had no design for the declaration of a ``Field``,
instead ``ModuleInput`` and ``ModuleResult`` represented the binding (the
declaration and the value).

*****************
Statement of Need
*****************

PluginPlay requires the user to declare the fields of a property type for
several reasons including: to restore the types of type-erased values,
provenance/documentation purposes, and to automate Python/C++ bindings. The
``Field`` class is introduced to model the declaration of a single field. The
first design kept both the declaration and the value in a single ``ModuleInput``
class. The second design distinguishes between the declaration, the value, and
the binding (i.e., a value associated with a declaration).

**************
Considerations
**************

The considerations are numbered so that discussions can refer to them. Those
marked *(v1)* are met by the first design. Those marked *(new)* are not.

FD1. A declaration, not a binding *(new)*
   The fields of a property type are fixed when the property type is declared.
   This means they are the same every time every time a module is called as that
   property type and do not need to propagate with the value. The first design
   coupled the two together leading to multiple sources of truth for the
   declaration. In v2, a ``Field`` holds no value. In particular, a field has no
   default and can not be optional: the caller will always provide a value for
   every input and the module will always provide a value for every result.
   Thus property types always bind all of their fields (see P7 of
   :ref:`designv2_statement_of_need`).

FD2. Name, type, and description *(v1, changed)*
   A field has a name, a type, and a description, which are held, checked,
   and compared as for every variable (see V1 to V4 of
   :ref:`designv2_variable`).

FD3. How an input is passed *(v1)*
   An input is declared as ``T`` or ``const T&``. A ``const T&`` input is
   held by the binding as a read-only reference, so the caller's object is not
   copied (see A3 of :ref:`designv2_any_value`); the caller is responsible for
   guaranteeing the object's lifetime. ``TypeInfo`` ignores references (see T1
   of :ref:`designv2_type_info`), so it is the ``Field`` which must record
   whether the input is passed by reference or value. Other references, and
   pointers, are compile errors, as in the first design. A result is declared
   only as ``T``: its value outlives the module's call.

FD4. No checks *(new)*
   The first design lets any ``ModuleInput`` carry checks, *e.g.*, that a
   value is positive, which are run whenever a value is bound. In NWChemEx
   checks are only used on parameters, *i.e.*, on module-specific inputs.
   An input is bound by the caller, in code, for one call, so a module which
   must reject some inputs checks them when it runs. A ``Field`` carries
   no checks (`YAGNI`_). Parameters keep them (see
   :ref:`designv2_parameter`).

FD5. Not transparent *(new)*
   The first design marks an input *transparent* or *opaque*, for
   memoization to decide whether to compare it. Nothing in the first design
   reads the mark, except printing. Memoization is out of scope, so a
   ``Field`` has no such mark (`YAGNI`_). A memoization design which
   needs one can add it, since it would only add a member.

FD6. Fixed by the property type *(new)*
   Only the property type declares and describes its fields. The first
   design lets a module change the declaration of one of its property
   type's inputs, through ``change_input``, *e.g.*, to make it optional.
   Every module which satisfies a property type is interchangeable with
   every other, so a field must mean the same thing for all of them.

FD7. Python parity *(v1, changed)*
   Python can read every part of a ``Field``. A property type declared
   in Python has no C++ types, so its fields have the type of an arbitrary
   Python object, ``pybind11::object``, and are passed by value. The first
   design leaves such a field without a type.

FD8. Accepted values *(v1, changed)*
   A field accepts a value if the value's type is exactly the declared type.
   Values are not converted, since the property type, which knows the C++
   types, already does so before it binds them (see A6 of
   :ref:`designv2_any_value`). There are two exceptions: a Python object is
   accepted by every field, and is converted by the property type when the
   value is read (see A7 of :ref:`designv2_any_value`), and a field declared in
   Python accepts every value (FD7). The first design also requires that a
   Python object can be converted. In the second design this is up to the
   property type, since a ``Field`` does not know the C++ type itself, only its
   ``TypeInfo``. When a value is checked is up to the ``Binding`` (see B3 of
   :ref:`designv2_binding`).

Not required
============

- **Equality.** The first design compares ``ModuleInput`` objects, since
  they hold values. Nothing compares declarations: property types are
  compared by their ``TypeInfo``.
- **Serialization.** As for ``AnyValue``, it is not designed here, but must
  not be prevented.

****************
Existing Options
****************

- The first design's ``ModuleInput`` and ``ModuleResult`` hold a declaration
  and a binding together (FD1), and ``ModuleInput`` adds a default,
  optionality, transparency, and checks (FD1, FD4, FD5). Both are PIMPL
  classes, for no reason the `PIMPL idiom`_ page names.
- The first design's ``FieldTuple`` holds the fields of a property type, as
  ``(name, ModuleInput)`` or ``(name, ModuleResult)`` pairs, together with
  their C++ types. It is part of the property type (see
  :ref:`designv2_property_type_class`), not a declaration of one field.

None of those choices separate the declaration from the binding, so ``Field``
is new.

******
Design
******

``Field`` is a small value class, derived from ``Variable``, which holds its
name, type, and description (FD2). Its own data member is an ordinary private
member: there is no reason for PIMPL.

.. code-block:: c++

   template<>
   struct ClassTraits<Field> : ClassTraits<Variable> {
       using value_type = AnyValue;
   };

   class Field : public Variable {
   private:
       using traits_type = ClassTraits<Field>;

   public:
       using string_type = typename traits_type::string_type;
       using rtti_type   = typename traits_type::rtti_type; // TypeInfo
       using value_type  = typename traits_type::value_type;

       Field(string_type name, rtti_type type, bool is_cref = false);

       // name(), type(), and description() are inherited (FD2)
       bool is_cref() const noexcept;               // FD3
       Field& set_description(string_type desc);    // FD2

       value_type validate(value_type value) const; // FD3, FD8, throws

   protected:
       void print_(std::ostream& os) const override; // Adds is_cref()

   private:
       bool m_is_cref_;
   };

   template<typename T>
   Field make_input_field(typename Field::string_type name);  // FD3
   template<typename T>
   Field make_result_field(typename Field::string_type name); // FD3

``make_input_field<T>`` accepts ``T`` and ``const T&``, and
``make_result_field<T>`` accepts only ``T``. Both reject any other type with
a ``static_assert``, take the ``TypeInfo`` from ``make_type_info<T>()``, and
set ``is_cref``. The constructor throws if ``name`` breaks the rule of V1 of
:ref:`designv2_variable`. The
constructor primarily exists for Python, which has no ``T``. A property type
makes its declarations with the two free functions; how the property type
holds the fields, in order, is part of the property type's design.

``set_description`` returns a reference, so that the first design's way of
describing a field still works:

.. code-block:: c++

   using str_t = const std::string&;
   auto rv     = pluginplay::declare_input().add_field<str_t>("String");
   rv.at("String").set_description("The string identifying the molecule");

``validate`` is what ``Binding`` requires of a declaration (see
:ref:`designv2_binding`). It throws if the value's type is not the declared one
(FD8), and otherwise returns the value to bind. Only an input declared as
``const T&`` may refer to an object (FD3), so for any other field, if
``validate`` is given an ``AnyValue`` which refers to an object, it returns a
copy which owns its value.

``print_`` adds ``is_cref`` to what ``Variable`` prints (see V8 of
:ref:`designv2_variable`).

Once the property type is declared, its declarations are never changed
(FD6): the property type hands out only read-only references to them.

``ClassTraits<Field>`` derives from ``ClassTraits<Variable>`` and adds the
type of a field's value.

Python
======

.. code-block:: python

   import pluginplay as pp

   for b in pt.inputs():   # pt is a property type
       f = b.variable()    # a pp.Field
       f.name()
       f.type()            # a TypeInfo
       f.is_cref()
       f.description()

   # A property type declared in Python (FD7)
   f = pp.Field("Molecule")  # type is pybind11::object, by value
   f.set_description("The molecule to compute the energy of")

From Python, the constructor takes only the name: the type is that of
``pybind11::object``, and ``is_cref`` is ``False``. ``pp.Field`` derives from
``pp.Variable``.

**********************
Further Considerations
**********************

- **One class for inputs and results.** Inputs and results differ only in
  ``is_cref``, which is always ``false`` for a result: ``make_result_field``
  rejects ``const T&``, and the property type keeps inputs and results in
  separate lists, so neither is mistaken for the other. Separate classes
  would add types, and Python bindings, without catching any error (`YAGNI`_).
  If inputs or results gain a second member which the other lacks, *e.g.*,
  a transparent mark for memoization (FD5), the class should be split as
  ``InputField`` and ``ResultField``, both derived from ``Field``, whose
  constructor is then protected.

.. _YAGNI: https://nwchemex.github.io/author/principles/yagni/
.. _PIMPL idiom: https://nwchemex.github.io/author/idioms/pimpl/
