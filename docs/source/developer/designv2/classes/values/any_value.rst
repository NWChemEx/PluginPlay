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
nothing). The value can be any copyable C++ object, or any Python object.
``AnyValue`` is PluginPlay's type-erased value (see the `type erasure
idiom`_): every input binding, result binding, and parameter binding holds its
value in one.

The first design already has this class, under the name ``AnyField``. This
page records what ``AnyValue`` must do. Where this page describes the first
design, it uses the first design's names, *i.e.*, ``AnyField`` and
``make_any_field``.

*****************
Statement of Need
*****************

PluginPlay treats the values of a module's bindings as opaque. PluginPlay can
do this because it only needs to be able to: look values up by name, compare
values, and print values. The type of the value is needed by the caller of a
module and the developer of a module, not PluginPlay. Therefore PluginPlay needs
a mechanism for opaquely holding an object, but with the ability to get the
original typed object back on request.

**************
Considerations
**************

The considerations are numbered so that discussions can refer to them. Those
marked *(v1)* are met by the first design. Those marked *(new)* are not.

Holding a value
===============

A1. Any copyable type *(v1)*
   Any copyable C++ type can be held. The first design's
   documentation also required ``operator<``, but no code used it. The second
   design does not require it (`YAGNI`_).

A2. Nothing *(v1)*
   An ``AnyValue`` may hold no value. A default-constructed ``AnyValue`` holds
   none, and ``reset`` returns one to holding none. Note that holding a
   ``nullptr`` (or a Python ``None`` object) is not the same as holding nothing,
   *i.e.*, an ``AnyValue`` holding a ``nullptr``, or a Python ``None`` object,
   holds a value.

A3. How the value is held *(v1)*
   Values used by a module are either owned by the caller, or are owned by the
   module. Thus a value is held in one of two ways:

   - by value, when the module wants to take ownership of the value; or
   - by read-only reference when the module only needs to read the value

   Conceptually, a mutable reference would be used when the module needs to
   change the value, but the user did not want to give up ownership. In modern
   C++, the ownership semantics are made more explicit by using move semantics
   in this scenario, which are already covered by ``AnyValue`` holding by value.

   The remaining scenario is when an ``AnyValue`` holds a read-only value. This
   would only be needed to guard against accidental modifications of a value
   that should not be modified. However, ``const AnyValue`` already provides
   this guarantee, so there is no need for a separate read-only value holder.

   Whether the ``AnyValue`` owns or aliases the value can be queried with
   ``owns_value``.

A4. Python objects *(v1)*
   A Python object can be held without converting it to a C++ type. A Python
   object is always owned, since Python counts its references, *i.e.,*, if all
   other references to the Python object are deleted, the ``AnyValue`` with
   the remaining reference will control the lifetime of the object. Copying
   such an ``AnyValue`` copies the handle, not the object, as Python's
   assignment does (see A11).

Getting the value back
======================

A5. As the requested type *(v1)*
   For an ``AnyValue`` holding a C++ object of type ``U``, ``any_cast<T>`` will
   return the value as ``T``, where ``T`` can be ``U``, ``const U``, or
   ``const U&``. If the ``AnyValue`` owns the value, ``T`` may also be ``U&``.
   Asking for any other type throws, and ``is_convertible<T>`` says, without
   throwing, whether ``any_cast<T>`` would succeed. The member function
   ``value<T>`` does the same, but never returns a ``U&``. It allows, *e.g.*,
   ``params.at("Threshold").value<double>()``, where ``at`` returns an
   ``AnyValue`` (see BM9 of :ref:`designv2_binding_map`).

A6. No implicit conversions
   For an ``AnyValue`` holding a C++ object of type ``U``, ``T`` in
   ``any_cast<T>`` must be ``U`` up to ``const`` and reference qualifiers. In
   other words, implicit (or explicit) conversions are not allowed, and in fact
   are not possible. This is because ``AnyValue`` knows ``U`` but not ``T`` and
   ``any_cast`` knows ``T``, but not ``U``. This is formalized by requiring all
   C++ conversion to occur in the property type (see
   :ref:`designv2_property_type_class`).

A7. From Python *(v1)*
   Python objects have dynamic types. When an ``AnyValue`` holds a handle to a
   Python object (*i.e.*, a ``pybind11::object``), the ``AnyValue`` does NOT
   know the original C++ type of the object and instead relies on the type
   conversions registered with Pybind11 to recover a C++ object. It is thus
   possible to call ``any_cast<T>`` with any ``T`` for which a registered
   conversion exists. For example, wrapping a Python ``int`` in an
   ``AnyValue`` and then calling ``any_cast<double>`` will succeed, even though
   A6 would not allow the C++ equivalent (*i.e.*, wrapping a C++ ``int`` in an
   ``AnyValue`` and then calling ``any_cast<double>`` would throw). Since the
   original C++ type is not known when wrapping a Python handle, it is not
   possible to restrict the Python behavior to be consistent with A6 and the
   present consideration makes the different behavior explicit. For the same
   reason ``type`` reports ``pybind11::object``, even for an object of a class
   bound with pybind11, and ``is_convertible<T>`` is how to ask whether the
   value can be used as a ``T``.

Operations beyond ``std::any``
==============================

A8. Equality *(v1)*
   ``operator==`` compares the held values, whichever way they are held. For
   example it would compare a ``U`` and a ``const U&`` by comparing the ``U`` to
   the referred-to ``U``. ``are_equal`` is similar, but also requires that they
   are held the same way, *e.g.*, ``const U&`` and ``U`` would not be equal
   even if the values are the same. This rule requires that the held type
   has ``operator==``.

A9. Printing *(v1)*
   ``print`` uses the held type's ``operator<<`` if it has one, and otherwise
   prints the type's name and the value's address.

A10. Portable type information *(v1, changed)*
   Implementing type-erasure requires run-time type information (RTTI). The
   first design relied on ``std::type_index`` for RTTI and provided
   ``type::rtti_equal``, in an attempt to get portable type information. In the
   second design we rely on a custom ``TypeInfo`` class (see
   :ref:`designv2_type_info`) to guarantee portable type information.

Copies
======

A11. Copies own their values *(v1)*
   Copying an ``AnyValue`` copies its value, whichever way it is held, as
   copying a ``std::any`` does. A copy of an ``AnyValue`` which holds a
   read-only reference therefore holds its own copy of the value, so a copy
   never relies on someone else to keep its value alive:

   .. code-block:: c++

      U x;
      auto any_x = make_any_value<const U&>(x); // refers to x, no copy
      auto any_y = any_x;                       // holds its own copy of x
      auto any_z = any_x.cref_clone();          // also refers to x

   ``cref_clone`` copies an ``AnyValue`` without copying the value: the result
   holds a read-only reference to the original's value, for when the caller
   knows that value lives long enough. A Python object is the exception: a
   copy shares the object (A4), since Python objects can not, in general, be
   copied.

   ``AnyValue`` does not share values between copies. Modules are immutable
   values, and every change to a module makes a variant which shares the
   bindings that did not change (see :ref:`designv2_module`). Values are
   shared by ``Binding``, which also ensures that a shared value is never
   changed (see :ref:`designv2_binding`).

A12. Thread safety *(v1)*
   Read-only operations on ``AnyValue`` objects may run in different threads
   at the same time, provided that the held type's read-only operations may.

A13. Moving the value out *(new)*
   ``any_cast<U>`` of an rvalue ``AnyValue`` moves the value out if the
   ``AnyValue`` owns its value, and copies it otherwise. Afterwards the
   ``AnyValue`` holds no value. A module's results reach its caller this way,
   so a result is copied only if something else keeps it, *e.g.*, a constant
   module, which keeps its results (see :ref:`designv2_constant_module`).
   Memoization is opt-in in the second design, so in the common case a result
   is never copied. The first design copies every result at least once (see
   `Further Considerations`_).

Python
======

A14. Python parity *(new)*
   Python can make an ``AnyValue`` (``make_any_value``), reset it, ask whether
   it holds a value or owns it, compare two, get its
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
  only as the exact held type. They can not hold a read-only reference,
  compare, or print, their type information is ``std::type_info``, which is not
  portable (A10), and they know nothing of Python.
- Boost.TypeErasure can add operations, *e.g.*, equality and printing, to a
  type-erased value, but it does not meet A3, A4, or A7, which would
  still have to be built on top of it, and adds a dependency.
- The first design's ``AnyField`` meets most of the considerations. It holds
  a ``boost::any`` inside a class template derived from a polymorphic base.
  The second type erasure is redundant, since the class template already
  knows the held type.

The second design keeps the first design's interface, apart from its names,
and replaces its
implementation with one that meets A10, A13, and A14, and does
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
       AnyValue(const AnyValue&);        // copies the value (A11)
       AnyValue(AnyValue&&) noexcept;
       AnyValue& operator=(const AnyValue&);
       AnyValue& operator=(AnyValue&&) noexcept;

       AnyValue cref_clone() const;      // read-only reference (A11)
       void swap(AnyValue& other) noexcept;
       void reset() noexcept;

       bool has_value() const noexcept;
       bool owns_value() const noexcept;

       rtti_type type() const noexcept;      // TypeInfo (A10)

       template<typename T>
       bool is_convertible() const noexcept; // A5

       template<typename T>
       T value() const&;                     // new (A5), never returns U&
       template<typename T>
       T value() &&;                         // new (A13), T must be U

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
   T any_cast(AnyValue&& da_any);            // new (A13), T must be U

``make_any_value<T>`` chooses how the value is held from ``T``: ``U`` holds
by value, and ``const U&`` by read-only reference. ``U&`` and ``const U`` are
compile errors, the latter so that asking for a read-only value does not
silently make a mutable one. ``type`` of an empty ``AnyValue``
returns the default ``TypeInfo``, which identifies ``void``. The first design
returns the type of ``std::nullptr_t`` instead, which is also the type of a
value an ``AnyValue`` can hold.

The first design's ``any_cast`` takes ``AnyType&&`` and checks with a
``static_assert`` that it is an ``AnyField``. The two overloads above do the
same with less code. ``pluginplay::type::any`` is kept, as an alias of
``AnyValue``.

``a.value<T>()`` is ``any_cast<T>`` of a ``const AnyValue&``, and
``std::move(a).value<T>()`` is ``any_cast<T>`` of an ``AnyValue&&``.

Implementation
==============

``AnyValue`` uses the `type erasure idiom`_, not PIMPL: it holds a pointer
to a polymorphic holder, so that it can hold any type. The pointer is a
``std::unique_ptr``, since copies do not share the holder (A11).

.. code-block:: c++

   namespace detail_ {

   class HolderBase {
   public:
       virtual ~HolderBase() noexcept = default;
       virtual std::unique_ptr<HolderBase> clone() const      = 0;
       virtual std::unique_ptr<HolderBase> cref_clone() const = 0;
       virtual TypeInfo type() const noexcept                 = 0;
       virtual bool owns_value() const noexcept               = 0;
       virtual bool value_equal(const HolderBase&) const      = 0;
       virtual bool are_equal(const HolderBase&) const        = 0;
       virtual std::ostream& print(std::ostream&) const       = 0;
       // returning a Python object, and the address of the held U, which
       // any_cast checks against the requested type
   };

   /// Holds a U, or a reference to a const U
   template<typename T>
   class Holder : public HolderBase { /* T m_value_; */ };

   /// Holds a Python object
   class PythonHolder : public HolderBase { /* pybind11::object */ };

   } // namespace detail_

In the idiom's terms, ``AnyValue`` is the holder, ``HolderBase`` the concept,
and ``Holder<T>`` and ``PythonHolder`` the models. ``Holder<T>`` stores the
value directly: a ``U`` or a ``std::reference_wrapper<const U>``.
``any_cast<T>`` compares the requested type with the held type, using
``TypeInfo``, and then casts the holder to ``Holder<...>`` to reach the value,
so there is no second type erasure.

Copying an ``AnyValue`` calls ``clone``, which returns a ``Holder<U>``
holding a copy of the value, whether the holder is a ``Holder<U>`` or a
``Holder<const U&>`` (A11). Cloning a ``PythonHolder`` returns a
``PythonHolder`` with a new handle to the same object. ``cref_clone`` returns a
``Holder<const U&>`` referring to the holder's value; for a ``PythonHolder``
it returns a clone, since a Python object is always owned (A4).

``any_cast<U>`` of an rvalue ``AnyValue`` moves the value out of the holder if
the holder is a ``Holder<U>``, and otherwise copies it, as ``any_cast<U>`` of
an lvalue does. Either way it then resets the ``AnyValue`` (A13).

Python
======

.. code-block:: python

   import pluginplay as pp

   a = pp.make_any_value([1, 2, 3])  # holds a Python object
   a.has_value()       # True
   a.owns_value()      # True
   a.type()            # TypeInfo
   a.value()           # the held value, as a Python object
   a == pp.make_any_value([1, 2, 3])  # True
   a.reset()

``value`` corresponds to ``value<T>``. Python has no types to request, so it
returns the held Python object, or converts the held C++ value with pybind11,
and throws if the C++ type is not exported to Python.

**********************
Further Considerations
**********************

- **Where results are still copied.** A13 only avoids copies if nothing
  else on the way from a module to its caller copies the result:

  - The property type must forward the results it wraps and unwrap them from
    an rvalue result map (see :ref:`designv2_property_type_class`). The first
    design does neither: ``wrap_results`` converts each result with
    ``static_cast<type>(value)``, which copies even when the module passes an
    rvalue, and ``unwrap_results`` copies it out of the ``AnyField``.
    ``Module::run_as`` also copied a property type's only result a third
    time; that copy has been removed from the first design.
  - Nothing else may share the result bindings when the caller unwraps
    them. The proposed run trace would, but only for the calls whose results it
    is asked to keep (see :ref:`designv2_run_trace`).
  - A constant module keeps its results, so its callers always get copies. A
    result which is expensive to copy can be declared as
    ``std::shared_ptr<const T>``, which the first design already supports.

.. _type erasure idiom: https://nwchemex.github.io/author/idioms/type_erasure/
.. _YAGNI: https://nwchemex.github.io/author/principles/yagni/
