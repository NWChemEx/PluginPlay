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

.. _designv2_variable:

########
Variable
########

A *variable* is a named place that can hold a value (see
:ref:`designv2_variables_and_bindings`). Think of them like ``x`` in the
C++ statement ``int x = 42;`` or the Python statement ``x = 42``, but with more
metadata. In PluginPlay, there are four kinds of variables:

- inputs and results (or together "fields"),
- parameters, and
- submodules.

The ``Variable`` class is code factorization for the common features of all
variable types. It holds: a name, a type, and a description. It is thus the base
class of ``Field`` (see :ref:`designv2_field`), ``Parameter`` (see
:ref:`designv2_parameter`), and ``Submodule`` (see
:ref:`designv2_submodule`).
Like the classes derived from it, a ``Variable`` holds no value.

The first design had no such class: ``ModuleInput``, ``ModuleResult``, and
``SubmoduleRequest`` each hold their own name (as the key of a map),
description, and type.

*****************
Statement of Need
*****************

Every kind of variable has shares state including a name, a type, and a
description. In all cases, the common state has the same meaning and must
follow the  same rules. Without a common base class, each declaration would
individually be responsible for holding, checking, and exporting the common
state. Similarly, code which needs to access this common state across variable
types (e.g., a path; see :ref:`designv2_path`) will have to be written for each
variable type (admittedly the duplication could be reduced using templates, for
example).

**************
Considerations
**************

The considerations are numbered so that discussions can refer to them. Those
marked *(v1)* are met by the first design. Those marked *(new)* are not.

V1. Name *(v1, changed)*
   A variable has a name, which is how PluginPlay, the module, and the user
   refer to it. Paths name variables (see :ref:`designv2_path`), so a name
   must be non-empty, must not contain ``/``, and must not be ``.`` or ``**``.
   The rule is the same for every kind, although paths only ever refer to
   parameters and submodules. The first design only required names to be unique keys in
   their respective maps.

V2. Type *(v1, changed)*
   A variable has a type, a ``TypeInfo`` (see :ref:`designv2_type_info`). For
   an input, a result, or a parameter, it is the type of the value; for a
   submodule, it is the type of the property type. The first design used
   ``std::type_index``, and left the type of a variable declared from Python
   unset; in the second design Python objects are of type ``pybind11::object``.

V3. Description *(v1, changed)*
   A variable has a description, meant to tell a human what the variable is.
   It is empty unless one is given. The first design throws if
   ``description`` is called on a variable without one. The second design
   returns an empty string, so that ``description`` has no precondition, and
   the design can drop ``has_description``.

V4. Name comparison *(v1)*
   Names are compared case-insensitively, as in the first design's maps. A
   ``Variable`` does not compare names itself. This is done by ``BindingMap``,
   which looks variables up by name (see :ref:`designv2_binding_map`).

V5. A read-only view of any variable *(new)*
   Code which needs only the name, type, or description, or which prints a
   variable (V8), takes a ``const Variable&``. Code which needs anything else
   the derived classes know should be written against the derived classes.

V6. Never on its own, never sliced *(new)*
   A ``Variable`` is always part of a ``Field``, a ``Parameter``, or a
   submodule declaration. It can not be made or copied on its own, so a derived
   declaration can not be copied into a ``Variable`` and lose its other
   members.

V7. Python parity *(new)*
   Python can read the name, type, and description of any variable, and
   ``isinstance(x, pp.Variable)`` is true of every declaration.

V8. Printing *(v1, changed)*
   Variables can be printed, which is useful for logging and debugging. Every
   variable prints its name, type, and description. The derived classes add
   what only they know: a ``Field`` adds whether it is passed by reference, and
   a ``Parameter`` adds the descriptions of its checks. All of this is printed
   even if the code which prints only has a ``const Variable&``, so
   ``Variable`` is polymorphic.

Not required
============

- **Equality.** As for the derived classes.
- **Serialization.** As for ``AnyValue``, it is not designed here, but must
  not be prevented.
- **Changing a declaration after it is made.** The owner of a declaration
  decides when it is fixed (see FD6 of :ref:`designv2_field` and PD8 of
  :ref:`designv2_parameter`), so ``Variable`` offers its derived classes a
  setter for the description, but no public one.

****************
Existing Options
****************

- The first design's ``ModuleInput``, ``ModuleResult``, and
  ``SubmoduleRequest`` share no base class. Each stores its type and
  description in its own PIMPL.
- A class holding the three members, which each declaration holds as a
  member, *i.e.*, composition, would share the code, but not the read-only
  view (V5): generic code would need an accessor for it on every kind.

``Variable`` is new.

******
Design
******

``Variable`` is a base class. It is polymorphic so that printing includes what
the derived class adds (V8). Its constructors and assignment operators are
protected (V6). Its data members are ordinary private members: there is no
reason for PIMPL.

.. code-block:: c++

   class Variable {
   private:
       using traits_type = ClassTraits<Variable>;

   public:
       using string_type = typename traits_type::string_type;
       using rtti_type   = typename traits_type::rtti_type; // TypeInfo

       virtual ~Variable() noexcept = default;

       const string_type& name() const noexcept;        // V1
       rtti_type type() const noexcept;                 // V2
       const string_type& description() const noexcept; // V3, may be empty

       std::ostream& print(std::ostream& os) const;     // V8

   protected:
       Variable(string_type name, rtti_type type);      // throws if V1 fails
       Variable(const Variable&)                = default;
       Variable(Variable&&) noexcept            = default;
       Variable& operator=(const Variable&)     = default;
       Variable& operator=(Variable&&) noexcept = default;

       void set_description_(string_type desc);         // V3

       // Writes what the derived class adds, by default nothing (V8)
       virtual void print_(std::ostream& os) const {}

   private:
       string_type m_name_;
       rtti_type m_type_;
       string_type m_description_;
   };

   std::ostream& operator<<(std::ostream& os, const Variable& v); // V8

Printing follows the `NVI idiom`_: ``print`` is not virtual, and writes the
part common to all variables, *i.e.*, the name, the type, and, if there is
one, the description. It then calls ``print_``, which the derived classes
override to write what they add. All variables are therefore printed in the
same format, on one line, and the one ``operator<<`` works for all of them. For
example, an input which is passed by reference, a parameter with a check, and
a result with neither a description nor anything to add are printed as:

.. code-block:: text

   Molecule (chemist::Molecule): The system of interest [by reference]
   Threshold (double): Integrals smaller than this are neglected [> 0]
   Energy (double)

Each derived class decides whether, and how, its description can be set, and
exposes ``set_description`` returning a reference to itself, so that chained
calls keep the derived type, *e.g.*, ``Field&``, or the builder
``add_parameter`` returns. A setter on ``Variable`` would return
``Variable&`` and end the chain.

``ClassTraits<Variable>`` derives from ``CommonTypes`` and adds
``rtti_type``, the ``TypeInfo``. ``ClassTraits`` of each derived class derives
from ``ClassTraits<Variable>``.

Python
======

.. code-block:: python

   import pluginplay as pp

   # v is any Field, Parameter, or submodule declaration
   isinstance(v, pp.Variable)  # True
   v.name()
   v.type()                    # a TypeInfo
   v.description()
   print(v)                    # the same text as in C++

``Variable`` is exported without a constructor, as the base of the exported
derived classes. Since ``Variable`` is polymorphic, pybind11 returns a
``const Variable&`` to Python as an object of the derived class.

**********************
Further Considerations
**********************

- **Equality for testing.** If unit tests of the derived classes want
  equality (see the Further Considerations of :ref:`designv2_field`), it is
  defined for each derived class, comparing the ``Variable`` part through a
  protected helper, so that a ``Field`` and a ``Parameter`` can never compare
  equal.

.. _NVI idiom: https://nwchemex.github.io/author/idioms/nvi/
