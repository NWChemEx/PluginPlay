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

.. _designv2_binding:

#######
Binding
#######

A *binding* is a variable together with the value it holds (see
:ref:`designv2_variables_and_bindings`). ``Binding<T>`` is the class for one
binding, where ``T`` is the class which declares the variable: ``Field`` (see
:ref:`designv2_field`) for an input or a result, ``Parameter`` (see
:ref:`designv2_parameter`) for a parameter, and ``Submodule`` (see
:ref:`designv2_submodule`) for a submodule. The declaration says what the
variable is and which values it accepts; the ``Binding`` knows whether the
variable is bound, and to what. Bindings are kept in a ``BindingMap<T>`` (see
:ref:`designv2_binding_map`).

In the first design ``ModuleInput`` and ``ModuleResult`` are both the
declaration and the binding.

*****************
Statement of Need
*****************

Input, result, and parameter bindings are made by different people at
different times, but all of them need the same logic:

- is there a value,
- can a specific value be bound,
- who else is using the value, and
- how does the caller return the value as a particular type?

If the declarations held the values, each declaration class would have to
repeat this logic. Furthermore, every copy of a value would copy its
declaration. ``Binding`` is introduced to implement the logic once, while
keeping the logic decoupled from the declaration.

**************
Considerations
**************

The considerations are numbered so that discussions can refer to them. Those
marked *(v1)* are met by the first design. Those marked *(new)* are not.

B1. Bound or unbound *(v1)*
   A binding holds a value, or it does not. ``has_value`` is the only test of
   whether a variable is bound. In particular, a default is not a special
   case: the developer's default for a parameter is the value held by the
   module implementation's binding (see
   :ref:`designv2_module_implementation`). ``reset`` unbinds the variable; it
   does not restore a default.

B2. Refers to its declaration *(new)*
   A binding refers to its variable's declaration, which it can not change,
   and does not copy it. All bindings of a variable therefore share one
   declaration, which stays the only source of truth (see FD1 of
   :ref:`designv2_field`).

B3. Validated when bound *(v1, changed)*
   Every value is validated when it is bound, regardless of how the binding is
   made. Because the declaration knows the type of the variable, the declaration
   decides which values are accepted, and whether a value is converted first
   (see PD4 of :ref:`designv2_parameter` and FD8 of :ref:`designv2_field`). If
   the value is accepted, the binding stores the converted value. If the value
   is not accepted, an error is thrown, and the binding is left as it was.

   Validating when the value is bound, rather than when it is read, means that
   an error is reported where the mistake was made, which can be far from the
   module which reads the value. Keeping the converted value means that it is
   converted only once, and that bindings can be compared as values of the
   declared type. The first design also validated when a value is bound, but,
   other than C strings, keeps the value as it was given.

B4. How the value is held *(v1)*
   Only a variable declared as ``const T&`` may hold a reference (see FD3 of
   :ref:`designv2_field`), and only if it is given an object which the caller
   keeps. All other bindings own their value:

   .. list-table::
      :header-rows: 1

      * - Declared as
        - Given an lvalue
        - Given an rvalue
      * - ``const T&``
        - refers to it
        - moves it
      * - ``T``
        - copies it, once
        - moves it

B5. Copies share the value *(new)*
   Every change to a module makes a new module, in which most bindings are
   the same as before (see :ref:`designv2_module`). Copying a binding
   therefore does not copy the value; the copies share it. Binding a new value
   replaces the shared value for that copy alone, and nothing changes a value
   in place, so a change to one copy is never seen by another. This is the
   simpler form of the `copy-on-write idiom`_.

B6. Copies never refer to the caller's object *(v1)*
   The exception to B5 is a binding which holds a reference. The object
   referred to only has to outlive the call, but a copy of the binding may be
   kept for longer, *e.g.*, by a constant module (see
   :ref:`designv2_constant_module`). The copy of such a binding holds its own
   copy of the object (see A11 of :ref:`designv2_any_value`), which further
   copies share. Passing bindings by reference, as is done when a module is
   called, copies nothing.

B7. Returning the value *(v1, changed)*
   ``value<U>`` returns the value as a ``U``, following the rules of
   ``any_cast`` (see A5 to A7 of :ref:`designv2_any_value`), so the first
   design's ``inputs.at("Threshold").value<double>()`` still works. If the
   variable is unbound, the error names it. The value is never returned as a
   ``U&``, since that would let one copy change the value of another. The
   first design allows ``U&``, but no code in NWChemEx uses it.

B8. Moving the value out *(new)*
   ``value<U>`` of an rvalue binding moves the value out if no other binding
   shares it, and copies it otherwise. The binding is unbound afterwards.
   This is how a result reaches the caller without being copied (see A13 of
   :ref:`designv2_any_value`).

B9. Equality *(v1, changed)*
   Two bindings are equal if both are unbound, or if both are bound and their
   values are equal. Bindings which share a value are equal without comparing
   it, so comparing a module with a slightly changed copy only compares the
   values which were changed. The declarations are not compared; matching
   bindings by name is done by the ``BindingMap``.

B10. Works for other kinds of variables *(new)*
   ``Binding`` gets the type of the value from the declaration's
   ``ClassTraits``. For fields and parameters it is ``AnyValue``. The value of
   a submodule is a module instead, so submodule bindings can use the same
   template.

B11. Python parity *(v1, changed)*
   Python can bind, unbind, read, print, and compare bindings.

B12. Printing *(v1)*
   Bindings can be printed, *e.g.*, to log the parameters a module was run
   with. A binding prints the name of its variable and the value, or that it is
   unbound. The rest of the declaration is printed by the variable (see V8 of
   :ref:`designv2_variable`). To print a parameter's default, print the binding
   of the module implementation (B1).

B13. Binding a value vs a submodule *(new)*
   Two parts of ``Binding`` depend on what kind of value it holds, not only on
   its type: how ``change`` turns what it is given into a value, and whether a
   copy may share the value (B6). Asking whether the value owns its object
   only makes sense for an ``AnyValue``. A module never refers to the
   caller's objects, so ``change`` takes a module as it is, and a copy of a
   submodule binding always shares its module. Supporting a new kind of value
   should not require changing ``Binding``.

Not required
============

- **Who made the binding.** Configuration bindings have an order of importance
  (see :ref:`designv2_variables_and_bindings`), so something has to know who
  made each of them. This does not apply to fields, and must not affect
  equality, so it is not part of ``Binding``. It will be addressed with
  overlays (see :ref:`designv2_overlay`).
- **Serialization.** As for ``AnyValue``, it is not designed here, but must
  not be prevented.

****************
Existing Options
****************

- The first design's ``ModuleInput`` and ``ModuleResult`` hold a declaration
  and a value (B2). ``ModuleInput`` copies its value whenever it is copied
  (B5). ``ModuleResult`` shares its value, but can not move it out (B8).
- ``AnyValue`` holds a value or nothing, but knows nothing of the declaration
  (B3), and copies its value whenever it is copied (B5).
- A ``std::pair`` of a declaration and an ``AnyValue`` would leave B3 to B8
  to every user of the pair.

``Binding`` is new. It keeps the names of ``ModuleInput``'s member functions:
``has_value``, ``change``, and ``value``.

******
Design
******

``Binding`` is a class template with ordinary private members: there is no
reason for PIMPL.

.. code-block:: c++

   template<typename T>
   struct ClassTraits<Binding<T>> : ClassTraits<T> {
       // value_type is inherited from ClassTraits<T> (B10)
       using variable_type      = T;
       using const_variable_ptr = std::shared_ptr<const variable_type>;
   };

   template<typename T>
   class Binding {
   private:
       using traits_type = ClassTraits<Binding<T>>;

   public:
       using variable_type      = typename traits_type::variable_type;
       using const_variable_ptr = typename traits_type::const_variable_ptr;
       using value_type         = typename traits_type::value_type;

       explicit Binding(const_variable_ptr variable);   // unbound

       Binding(const Binding& other);                   // B5, B6, B13
       Binding(Binding&& other) noexcept;
       Binding& operator=(const Binding& other);
       Binding& operator=(Binding&& other) noexcept;

       const variable_type& variable() const noexcept;  // B2

       bool has_value() const noexcept;                 // B1
       void reset() noexcept;                           // B1

       template<typename U>
       Binding& change(U&& value);                      // B3, B4, B13

       template<typename U = void>                      // void: see below
       detail_::value_t<value_type, U> value() const&;  // B7
       template<typename U>
       U value() &&;                                    // B8

       template<typename PT, typename... Args>
       auto run_as(Args&&... args) const;               // submodules only

       bool operator==(const Binding& rhs) const;       // B9
       bool operator!=(const Binding& rhs) const;

       std::ostream& print(std::ostream& os) const;     // B12

   private:
       const_variable_ptr m_variable_;                  // never null
       std::shared_ptr<value_type> m_value_;            // null if unbound
   };

   template<typename T>
   std::ostream& operator<<(std::ostream& os, const Binding<T>& b); // B12

The constructor throws if it is given a null pointer.

``print`` writes one line, using the value's own ``print`` (see A9 of
:ref:`designv2_any_value`):

.. code-block:: text

   Threshold = 1e-16
   Step Size is unbound

``change`` makes a ``value_type`` from what it is given (see `Values and
Modules`_), passes that to the declaration's ``validate``, and only then
replaces ``m_value_`` with what ``validate`` returns. For an ``AnyValue``,
what it is given is wrapped as follows:

- an ``AnyValue`` is used as it is;
- an array, *i.e.*, a string literal, is wrapped as the pointer it decays to;
- any other lvalue is wrapped as a read-only reference; and
- any other rvalue is moved into the ``AnyValue``.

``change`` does not need to know how the variable was declared. ``validate``
returns the value to hold, and if the ``AnyValue`` refers to an object, but
the variable must own its value, ``validate`` returns a copy which owns it.
This is the one copy in the table of B4.

``Binding`` requires the following of ``T``:

- ``ClassTraits<T>::value_type``, the type of the value;
- ``value_type validate(value_type value) const``, which returns the value to
  hold, or throws if ``value`` is not accepted; and
- a specialization of ``detail_::BoundValue`` for ``value_type`` (see `Values
  and Modules`_).

``m_value_`` points to a ``value_type``, rather than a ``const value_type``,
only so that the value can be moved out (B8). No member function returns a
reference through which it can be changed. ``value`` of an rvalue binding
moves from ``*m_value_`` only if ``m_value_.use_count()`` is 1. It does not
accept a reference for ``U``, which would dangle.

Values and Modules
==================

The two parts of ``Binding`` which depend on the kind of value (B13) are
written in a class template in ``detail_``, which ``Binding`` uses with its
``value_type``:

.. code-block:: c++

   namespace detail_ {

   template<typename V>
   struct BoundValue; // one specialization per value_type

   template<>
   struct BoundValue<AnyValue> {
       // Makes the value change() passes to validate()
       template<typename U>
       static AnyValue make(U&& value);
       // Whether a copy of the binding may share the value (B6)
       static bool owns(const AnyValue& value) noexcept;
   };

   template<>
   struct BoundValue<Module> {
       static Module make(Module module);                // returns module
       static bool owns(const Module&) noexcept { return true; }

       // For submodule bindings only, see below
       using default_type = const Module&;
       template<typename PT, typename... Args>
       static auto run_as(const Binding<Submodule>& b, Args&&... args);
   };

   // The type value<U>() returns: U, or default_type if U is void
   template<typename V, typename U>
   struct ValueType {
       using type = U;
   };
   template<typename V>
   struct ValueType<V, void> {
       using type = typename BoundValue<V>::default_type;
   };
   template<typename V, typename U>
   using value_t = typename ValueType<V, U>::type;

   } // namespace detail_

``BoundValue<AnyValue>::make`` follows the rules for ``change`` above, and
``owns`` returns ``value.owns_value()``. The copy constructor of ``Binding``
copies the value only if ``owns`` is false (B6). A ``Module`` is given to
``change`` by value, so the caller decides whether it is copied or moved, and
since modules never refer to the caller's objects, a copy of a submodule
binding always shares its module (see SM5 of :ref:`designv2_submodule`). A
new kind of value needs only a new specialization, and ``Binding`` itself is
not changed.

Two members of ``Binding`` exist only for submodule bindings, so that a
module's code calls its submodules as in the first design, *e.g.*,
``submods.at("Fock builder").run_as<PT>(args...)`` and
``submods.at("ERIs").value()``. ``run_as`` forwards to
``BoundValue<value_type>::run_as``, and ``value`` without a type returns a
``BoundValue<value_type>::default_type``. ``value_t`` looks up
``default_type`` only when ``value`` is called without a type. If it were the
default of ``U`` itself, ``Binding<Field>`` would not compile at all.
``BoundValue<Module>`` defines both; ``BoundValue<AnyValue>`` defines
neither, so using them on a field or parameter binding is a compile error.
``BoundValue<Module>::run_as`` checks that ``PT`` is the submodule's
property type, and calls the module.

Python
======

.. code-block:: python

   import pluginplay as pp

   b = module.parameters().at("Threshold")  # a pp.ParameterBinding
   b.variable()          # the pp.Parameter
   b.has_value()
   b.value()             # the value, as a Python object
   print(b)              # Threshold = 1e-16

   c = copy.copy(b)      # shares the value
   c.change(1.0e-6)      # b is not changed
   b == c                # False
   c.reset()

Python has no templates, so each kind of binding is exported under its own
name: ``pp.FieldBinding``, ``pp.ParameterBinding``, and
``pp.SubmoduleBinding``. As for ``AnyValue.value``, ``value`` takes no type
and returns a Python object, which for a submodule binding is a ``pp.Module``.

**********************
Further Considerations
**********************

- **Mutable Python objects.** Copying an ``AnyValue`` which holds a Python
  object copies the handle, not the object (see A4 of
  :ref:`designv2_any_value`). If a ``list`` is bound to a parameter of a module
  written in Python, and the ``list`` is changed afterwards, the module's
  parameter changes too, even though modules are immutable. The parameters of
  C++ modules are safe, because the Python object is converted to a C++ object
  when it is bound (see PD6 of :ref:`designv2_parameter`).
- **Moving out in multithreaded code.** If ``use_count`` is 1 no other thread
  can start to share the value, but ``use_count`` does not synchronize with a
  thread which has just stopped sharing it. The implementation needs an
  acquire fence between the check and the move.

.. _copy-on-write idiom: https://nwchemex.github.io/author/idioms/copy_on_write/
