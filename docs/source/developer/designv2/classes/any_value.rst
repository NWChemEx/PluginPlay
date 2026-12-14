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

.. _designv2_any_value:

########
AnyValue
########

``AnyValue`` is used to hold a value whose type is known at run time (or holds
nothing). The value can be any copyable C++ object, or a Python object.
``AnyValue`` is PluginPlay's type-erased value (see the `type erasure
idiom`_): every input binding, result binding, and parameter binding holds its
value in one.

The first design already has this class, under the name ``AnyField``. This
page records what it must do, which the first design's code and
documentation leave implicit, and what the second design changes, including
its name (see `Further Considerations`_). Where this page describes the first
design, it uses the first design's names.

*****************
Statement of Need
*****************

The values of a module's bindings have different types, but PluginPlay must
store them together, *e.g.*, all the parameter bindings of a module, look
them up by name, compare them, and print them. Much of PluginPlay handles
values without knowing their types at compile time: an overlay rule's value, a
constant module's entries, inspecting a module graph, and every value that
comes from Python. A module only learns a value's type when it asks for the
value as a type. PluginPlay therefore needs a type that can hold a value of any
type, and that gives the value back as the type the module asks for, when the
value has that type.

**************
Considerations
**************

The considerations are numbered so that discussions can refer to them. Those
marked *(v1)* are met by the first design. Those marked *(new)* are not.

Holding a value
===============

A1. Any copyable type *(v1)*
   A value of any copyable C++ type can be held. The first design's
   documentation also requires ``operator<``, but no code uses it. The second
   design does not require it (`YAGNI`_): the requirement would stop types
   which can not be ordered, *e.g.*, ``std::complex<double>``, from being
   held, for no benefit.

A2. Nothing *(v1)*
   An ``AnyValue`` may hold no value. A default-constructed ``AnyValue`` holds
   none, and ``reset`` returns one to holding none.

A3. How the value is held *(v1)*
   A value is held in one of three ways:

   - by value, which the holder may change;
   - by read-only value; or
   - by read-only reference to a value that the ``AnyValue`` does not own,
     so that a large value is not copied.

   A value can not be held by mutable reference. A user can ask whether the
   value is owned (``owns_value``) and whether it is read-only. The first
   design only answers the second question internally.

A4. Python objects *(v1)*
   A Python object can be held without converting it to a C++ type. A Python
   object is always owned, since Python counts its references.

Getting the value back
======================

A5. As the requested type *(v1)*
   ``any_cast<T>`` returns the value as ``T``, where ``T`` is ``U``, ``const
   U``, or ``const U&`` for the held type ``U``. ``T`` may also be ``U&``, if
   the value is held by mutable value. Asking for any other type throws, and
   ``is_convertible<T>`` says, without throwing, whether ``any_cast<T>`` would
   succeed.

A6. No implicit conversions
   The held type must be ``U`` exactly, after removing ``const`` and
   references. ``any_cast<double>`` of a held ``int`` throws. This is true of
   the first design too: its implicit conversions, *e.g.*, from a ``const
   char*`` argument to a ``std::string`` input, happen in the property type,
   which converts the argument to the input's type *before* wrapping it, while
   both types are known at compile time. An ``AnyValue`` knows only the held
   type, and ``any_cast`` knows only the requested type, so neither can apply a
   C++ conversion between them. The second design keeps conversion in the
   property type (see :ref:`designv2_property_type`).

A7. From Python *(v1)*
   A held Python object is returned as ``T`` by converting it with pybind11.
   This is the one place where a conversion happens, *e.g.*, a Python ``int``
   returned as ``double``, because pybind11 converts at run time. A held C++
   value can be returned as a Python object if its type is exported to Python.

Operations beyond ``std::any``
==============================

A8. Equality *(v1, changed)*
   ``operator==`` compares the held values, whichever way they are held.
   ``are_equal`` also requires that they are held the same way. In the first
   design a type without ``operator==`` can not be held. In the second design
   it can, and two such values are equal only if they are the same object. A
   constant module compares input bindings to find its entries, and this rule
   can only make it miss an entry, never return a result for the wrong inputs.

A9. Printing *(v1)*
   ``print`` uses the held type's ``operator<<`` if it has one, and otherwise
   prints the type's name and the value's address.

A10. Portable type information *(v1, changed)*
   ``type`` returns the held type's run-time type information (RTTI). Two RTTI
   objects for the same C++ type compare equal even when they come from
   different shared libraries. ``std::type_index`` does not guarantee this:
   when plugins are loaded by Python, two ``std::type_index`` of one type may
   compare unequal. The first design returns ``std::type_index`` and provides
   ``type::rtti_equal``, which also compares the names, but only where it is
   called. In the second design the RTTI type's ``operator==`` compares the
   names itself, so every comparison is portable. The RTTI type also gives the
   type's human-readable name, and is exported to Python. It is its own class,
   ``TypeInfo`` (see :ref:`designv2_type_info`).

Copies
======

A11. Cheap copies *(new)*
   Modules are immutable values, and every change to a module makes a new one
   which shares the bindings it did not change (see :ref:`designv2_module`).
   Copying an ``AnyValue`` therefore shares the held value instead of copying
   it (except for the case in A12), and a value is copied only before it is
   changed, *i.e.*, when ``U&`` is
   requested from a shared value (the `copy-on-write idiom`_). The first design
   copies the value on every copy.

A12. Copies never refer to values they do not own *(v1, changed)*
   An ``AnyValue`` which holds a read-only reference relies on whoever made it
   to keep the referred-to value alive for as long as the ``AnyValue`` is
   used. A copy can be passed anywhere, *e.g.*, into the entries a constant
   module keeps, where nobody can ensure that. So a copy of such an
   ``AnyValue`` holds its own copy of the value:

   .. code-block:: c++

      U x;
      auto any_x = make_any_value<const U&>(x); // refers to x, no copy
      auto any_y = any_x;                       // holds its own copy of x
      auto any_z = any_x.cref_clone();          // also refers to x

   This is the only case in which copying an ``AnyValue`` copies its value.
   ``cref_clone`` copies an ``AnyValue`` without copying the value: the result
   holds a read-only reference to the original's value, for when the caller
   knows that value lives long enough.

   A copy holds its value as read-only if, and only if, the original does, so
   a copy of a read-only reference holds a read-only value, and only
   ``owns_value`` differs between the two. In the first design every copy
   holds a mutable value, even a copy of a read-only one.

A13. Thread safety *(new)*
   Read-only operations on ``AnyValue`` objects which share a value may run in
   different threads at the same time.

Python
======

A14. Moving the value out *(new)*
   ``any_cast<U>`` of an rvalue ``AnyValue`` moves the value out if the
   ``AnyValue`` is the only owner of its value and holds it by (mutable)
   value, and copies it otherwise. Afterwards the ``AnyValue`` holds no value.
   A module's results reach its caller this way, so a result is copied only if
   something else also holds it, *e.g.*, a constant module, which keeps its
   results (see :ref:`designv2_constant_module`). Memoization is opt-in in
   the second design, so in the common case a result is never copied. The
   first design copies every result at least once (see
   `Further Considerations`_).

A15. Python parity *(new)*
   Python can make an ``AnyValue`` (``make_any_value``), reset it, ask whether
   it holds a value, owns it, or holds it read-only, compare two, get its
   ``TypeInfo``, and get its value back as a Python object. The first design
   exports only ``make_any_field``, the constructor, ``reset``, the
   comparisons, ``has_value``, and ``owns_value``.

Not required
============

- **Serialization.** The first design declares ``save`` and ``load`` but
  does not implement them. Serialization is needed for memoization and
  checkpointing, which are out of scope, so it is not designed here
  (`YAGNI`_). The design must not prevent adding it.
- **Hashing.** Nothing in the second design needs to hash values.

****************
Existing Options
****************

- ``std::any`` and ``boost::any`` hold any copyable type, and give it back
  only as the exact held type. They can not hold a read-only value, compare,
  or print, their type information is ``std::type_info``, which is not
  portable (A10), and they know nothing of Python.
- Boost.TypeErasure can add operations, *e.g.*, equality and printing, to a
  type-erased value, but it does not meet A3, A4, A7, or A11, which would
  still have to be built on top of it, and adds a dependency.
- The first design's ``AnyField`` meets most of the considerations. It holds
  a ``boost::any`` inside a class template derived from a polymorphic base.
  The second type erasure is redundant, since the class template already
  knows the held type.

The second design keeps the first design's interface, apart from its names,
and replaces its
implementation with one that meets A8, A10, A11, A13, A14, and A15, and does
not use ``boost::any``.

******
Design
******

Interface
=========

The interface is the first design's, with the additions marked:

.. code-block:: c++

   class AnyValue {
   private:
       using traits_type = ClassTraits<AnyValue>;

   public:
       using rtti_type = typename traits_type::rtti_type; // TypeInfo

       AnyValue() noexcept;              // holds no value
       AnyValue(const AnyValue&);        // shares (A11) or copies (A12)
       AnyValue(AnyValue&&) noexcept;
       AnyValue& operator=(const AnyValue&);
       AnyValue& operator=(AnyValue&&) noexcept;

       AnyValue cref_clone() const;      // read-only reference (A12)
       void swap(AnyValue& other) noexcept;
       void reset() noexcept;

       bool has_value() const noexcept;
       bool owns_value() const noexcept;
       bool is_read_only() const noexcept;   // new (A3)

       rtti_type type() const noexcept;      // TypeInfo (A10)

       template<typename T>
       bool is_convertible() const noexcept; // A5

       bool operator==(const AnyValue& rhs) const noexcept; // A8
       bool are_equal(const AnyValue& rhs) const noexcept;  // A8

       std::ostream& print(std::ostream& os) const;         // A9
   };

   template<typename T, typename... Args>
   AnyValue make_any_value(Args&&... args);  // A1, A3

   template<typename T>
   T any_cast(AnyValue& da_any);             // A5
   template<typename T>
   T any_cast(const AnyValue& da_any);       // A5, never returns U&
   template<typename T>
   T any_cast(AnyValue&& da_any);            // new (A14), T must be U

``make_any_value<T>`` chooses how the value is held from ``T``: ``U`` holds
by value, ``const U`` by read-only value, and ``const U&`` by read-only
reference. ``U&`` is a compile error. ``type`` of an empty ``AnyValue``
returns the default ``TypeInfo``, which identifies ``void``. The first design
returns the type of ``std::nullptr_t`` instead, which is also the type of a
value an ``AnyValue`` can hold.

The first design's ``any_cast`` takes ``AnyType&&`` and checks with a
``static_assert`` that it is an ``AnyField``. The two overloads above do the
same with less code. ``pluginplay::type::any`` is kept, as an alias of
``AnyValue``.

Implementation
==============

``AnyValue`` uses the `type erasure idiom`_, not PIMPL: it holds a pointer
to a polymorphic holder, so that it can hold any type. The pointer is a
``std::shared_ptr``, so that copies share the holder (A11).

.. code-block:: c++

   namespace detail_ {

   class HolderBase {
   public:
       virtual ~HolderBase() noexcept = default;
       virtual std::shared_ptr<HolderBase> clone() const      = 0;
       virtual std::shared_ptr<HolderBase> cref_clone() const = 0;
       virtual TypeInfo type() const noexcept                 = 0;
       virtual bool owns_value() const noexcept               = 0;
       virtual bool is_read_only() const noexcept             = 0;
       virtual bool value_equal(const HolderBase&) const      = 0;
       virtual bool are_equal(const HolderBase&) const        = 0;
       virtual std::ostream& print(std::ostream&) const       = 0;
       // returning a Python object, and the address of the held U, which
       // any_cast checks against the requested type
   };

   /// Holds a U, a const U, or a reference to a const U
   template<typename T>
   class Holder : public HolderBase { /* T m_value_; */ };

   /// Holds a Python object
   class PythonHolder : public HolderBase { /* pybind11::object */ };

   } // namespace detail_

In the idiom's terms, ``AnyValue`` is the holder, ``HolderBase`` the concept,
and ``Holder<T>`` and ``PythonHolder`` the models. ``Holder<T>`` stores the
value directly: a ``U``, a ``const U``, or a
``std::reference_wrapper<const U>``. ``any_cast<T>`` compares the requested
type with the held type, using ``TypeInfo``, and then casts the holder to
``Holder<...>`` to reach the value, so there is no second type erasure.

Copying an ``AnyValue`` copies the ``std::shared_ptr`` if the holder owns its
value, *i.e.*, if it is a ``Holder<U>``, a ``Holder<const U>``, or a
``PythonHolder``, so the copy shares the holder (A11). If the holder is a
``Holder<const U&>``, the copy calls ``clone`` instead, which returns a
``Holder<const U>`` holding a copy of the referred-to value (A12). ``clone``
otherwise returns a holder of the same kind as its own, so a copy is
read-only if, and only if, the original is. ``cref_clone`` returns a
``Holder<const U&>`` referring to the holder's value; for a ``PythonHolder``
it shares the holder, since a Python object is always owned (A4).

When ``any_cast<U&>`` is called on an ``AnyValue`` whose holder is shared, the
``AnyValue`` first replaces its holder with a clone, so that the change is not
seen by the copies that share the old holder.

``any_cast<U>`` of an rvalue ``AnyValue`` moves the value out of the holder if
the holder is a ``Holder<U>`` and the ``std::shared_ptr``'s ``use_count`` is
one, and otherwise copies it, as ``any_cast<U>`` of an lvalue does. Either way
it then resets the ``AnyValue``. The check is safe when other threads hold
copies (A13): if the count is one, the ``AnyValue`` being cast holds the only
handle to the holder, and it is an rvalue the caller owns, so no other thread
can be copying it.

Python
======

.. code-block:: python

   import pluginplay as pp

   a = pp.make_any_value([1, 2, 3])  # holds a Python object
   a.has_value()       # True
   a.owns_value()      # True
   a.is_read_only()    # False
   a.type()            # TypeInfo
   a.value()           # the held value, as a Python object
   a == pp.make_any_value([1, 2, 3])  # True
   a.reset()

``value`` corresponds to ``any_cast``. Python has no types to request, so it
returns the held Python object, or converts the held C++ value with pybind11,
and throws if the C++ type is not exported to Python.

**********************
Further Considerations
**********************

- **Where results are still copied.** A14 only avoids copies if nothing
  else on the way from a module to its caller copies the result:

  - The property type must forward the results it wraps and unwrap them from
    an rvalue result map (see :ref:`designv2_property_type`). The first design
    does neither: ``wrap_results`` converts each result with
    ``static_cast<type>(value)``, which copies even when the module passes an
    rvalue, and ``unwrap_results`` copies it out of the ``AnyField``.
    ``Module::run_as`` also copied a property type's only result a third
    time; that copy has been removed from the first design.
  - The run trace must not keep result values, or every result is shared
    while the caller unwraps it, and is copied (see
    :ref:`designv2_run_trace`).
  - A constant module keeps its results, so its callers always get copies. A
    result which is expensive to copy can be declared as
    ``std::shared_ptr<const T>``, which the first design already supports.

.. _type erasure idiom: https://nwchemex.github.io/author/idioms/type_erasure/
.. _copy-on-write idiom: https://nwchemex.github.io/author/idioms/copy_on_write/
.. _YAGNI: https://nwchemex.github.io/author/principles/yagni/
