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

.. _designv2_type_info:

########
TypeInfo
########

``TypeInfo`` identifies a C++ type at run time. It is PluginPlay's run-time
type information (RTTI): ``AnyValue`` reports the type of its value as a
``TypeInfo``, and property types and submodules are identified by one. Two
``TypeInfo`` objects for the same type compare equal, even when they were
made in different shared libraries.

*****************
Statement of Need
*****************

PluginPlay compares types at run time: whether a value has the type a module
asks for, and whether a module satisfies the property type a submodule needs.
C++ provides ``std::type_info``, through ``typeid``, and
``std::type_index``, which wraps it. Neither is enough:

- **They are not portable across shared libraries.** A plugin is a shared
  library, usually loaded by Python. Depending on the standard library and on
  how the libraries were loaded, two ``std::type_info`` objects for one type,
  made in different libraries, can compare unequal. The first design met this
  in practice: it added ``type::rtti_equal``, which falls back to comparing
  the types' names. But it helps only where it is called; every other
  ``operator==`` on a ``std::type_index`` can still be wrong.
- **Their hashes do not match a portable comparison.**
  ``std::type_info::hash_code`` may hash the object's address, so two objects
  that compare equal by name may hash differently, and a hash table keyed on
  them finds neither. The first design's Python ``__hash__`` uses
  ``hash_code``.
- **Their names are not readable.** ``name`` returns the mangled name, *e.g.*,
  ``NSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEE``. Error messages need
  the demangled name, *e.g.*, ``std::__cxx11::basic_string<char,
  std::char_traits<char>, std::allocator<char>>``.
- **Python can not use them.** pybind11 does not export them, so the first
  design wraps ``std::type_index`` in a second class, ``PyTypeInfo``, for
  Python.

**************
Considerations
**************

T1. Identifies a type
   A ``TypeInfo`` is made from a C++ type, or from a ``std::type_info``. Like
   ``typeid``, it ignores top-level ``const``, ``volatile``, and references:
   ``const U&`` and ``U`` have the same ``TypeInfo``. Whether a value is held
   read-only is reported by ``AnyValue``, not by its type.

T2. Portable equality
   Two ``TypeInfo`` objects compare equal if, and only if, they identify the
   same type, wherever they were made. They are compared by their types'
   mangled names. Since mangling is consistent within an ABI (and two libraries
   built with different ABIs can not exchange values), using the mangled name
   ensures portability.

T3. Consistent ordering and hashing
   ``TypeInfo`` can be the key of ordered and unordered containers, in C++ and
   in Python. Its ordering and its hash are computed from the same name as its
   equality, so equal ``TypeInfo`` objects have equal hashes.

T4. Readable names
   ``name`` returns the demangled name, for messages and printing.
   ``mangled_name`` returns the name equality is computed from.

T5. No empty state
   A default-constructed ``TypeInfo`` identifies ``void``, which no value can
   have, and stands for "no type", *e.g.*, the type of an empty ``AnyValue``.
   There is no empty/null ``TypeInfo``, so no member function has a
   precondition.

T6. Cheap
   A ``TypeInfo`` is the size of a pointer, and copying, comparing equal
   objects made in one library, and hashing never allocate.

T7. One class for C++ and Python
   The same class is used from C++ and exported to Python, replacing both
   ``std::type_index`` and ``PyTypeInfo``. From Python a ``TypeInfo`` can be
   printed, compared, ordered, and hashed, so it can be a ``dict`` key.
   Python can also make a ``TypeInfo`` from a Python class: a class bound
   with pybind11 gives the C++ type it binds, and any other class gives
   ``pybind11::object``, the C++ type of an arbitrary Python object.

****************
Existing Options
****************

- ``std::type_info`` and ``std::type_index`` fail T2, T3, T4, and T7 (see
  `Statement of Need`_).
- The first design's ``type::rtti_equal`` meets T2, but only where it is
  called, and its ``PyTypeInfo`` meets T7 only for Python, uses ``hash_code``
  (failing T3), and has an empty state.
- Boost.TypeIndex's ``stl_type_index`` adds a readable ``pretty_name``, but
  compares like ``std::type_index``. Its ``ctti_type_index`` works without
  RTTI, by parsing the compiler's ``__PRETTY_FUNCTION__`` string, but that
  string differs between GCC and Clang, so two libraries built with different
  compilers would disagree, and it adds a dependency.
- Utilities' ``utilities::printing::Demangler`` demangles a
  ``std::type_info``'s name. It meets T4, but nothing else, and its only users
  are PluginPlay and Integrals, both of which use it to put type names in
  messages. Since every such name will come from a ``TypeInfo``, this design
  absorbs it: demangling becomes part of ``TypeInfo`` (see
  `Caveats and Further Considerations`_).

******
Design
******

``TypeInfo`` holds a pointer to the ``std::type_info`` of its type. Equal
pointers mean equal types. Otherwise, the mangled names are compared. The
pointer can not dangle on its own: ``typeid`` returns an object which lives
until the end of the program, so only unloading the library which defines the
type could invalidate it (see `Caveats and Further Considerations`_).

.. code-block:: c++

   class TypeInfo {
   private:
       using traits_type = ClassTraits<TypeInfo>;

   public:
       using string_type = typename traits_type::string_type;
       using size_type   = typename traits_type::size_type;

       TypeInfo() noexcept;                              // void (T5)
       explicit TypeInfo(const std::type_info& t) noexcept;

       string_type name() const;                         // demangled (T4)
       const char* mangled_name() const noexcept;        // T4

       size_type hash() const noexcept;                  // of the name (T3)

       bool operator==(const TypeInfo& rhs) const noexcept; // T2
       bool operator!=(const TypeInfo& rhs) const noexcept;
       bool operator<(const TypeInfo& rhs) const noexcept;  // T3

   private:
       const std::type_info* m_type_; // never null
   };

   template<typename T>
   TypeInfo make_type_info() noexcept { return TypeInfo(typeid(T)); }

   std::ostream& operator<<(std::ostream& os, const TypeInfo& t); // name()

   template<>
   struct std::hash<pluginplay::TypeInfo>; // calls hash()

``operator==`` first compares the pointers, and only compares the names with
``std::strcmp`` if they differ, so comparing two ``TypeInfo`` objects made in
one library costs a pointer comparison. ``operator<`` orders by
``std::strcmp`` of the mangled names, and ``hash`` hashes the mangled name as
a ``std::string_view``. ``name`` does what ``Demangler`` does: it demangles
the mangled name with ``abi::__cxa_demangle``, falls back to the mangled name
if that fails or ``<cxxabi.h>`` is not available, and removes spaces before a
``>`` (GCC and Clang differ there). Demangling is an implementation detail of
``name``; there is no separate demangler class.

``ClassTraits<TypeInfo>`` derives from ``CommonTypes`` and adds no types of
its own.

Python
======

.. code-block:: python

   import pluginplay as pp

   pp.TypeInfo()                  # void
   pp.TypeInfo(chemist.Molecule)  # chemist::Molecule
   pp.TypeInfo(int)               # pybind11::object
   pp.TypeInfo(type(x))           # the TypeInfo of an object x

   t = a.type()       # a TypeInfo, e.g., from an AnyValue
   str(t)             # the demangled name
   t.mangled_name()
   t == pp.TypeInfo() # False, unless a holds no value
   {t: "value"}       # usable as a dict key
   sorted([t, u])

Python gets ``TypeInfo`` objects from other objects, *e.g.*, from
``AnyValue.type`` or a property type's ``type``, or makes one from a Python
class. The constructor which takes a Python class exists only in the Python
bindings, so the C++ class does not depend on pybind11. It looks the class up
in pybind11's registry of bound classes with
``pybind11::detail::get_type_info``, which returns the pybind11 record of the
class, or of its nearest bound base class, or ``nullptr`` if neither is
bound. The record's ``cpptype`` member is the ``std::type_info`` of the bound
C++ type, so a ``TypeInfo`` made from a bound class is the same as one made in
C++. A class which is not bound, *e.g.*, ``int`` or a class written in
Python, has no single C++ type (pybind11 can convert a Python ``int`` to
several), so its ``TypeInfo`` is that of ``pybind11::object``.

**********************************
Caveats and Further Considerations
**********************************

- **Types with internal linkage.** Two types declared in unnamed namespaces,
  or as local classes, in different source files, are different types, but
  can have the same mangled name, so ``TypeInfo`` would call them equal.
  Values, property types, and modules which are exchanged between libraries
  should have types with external linkage, which they need anyway to be used
  by more than one library.
- **Compilers.** Name comparison relies on GCC and Clang mangling a type the
  same way. They follow the same ABI, and differences are compiler bugs, which
  have been seen, *e.g.*, for C++20 concepts. Compilers which do not follow
  the Itanium ABI, *e.g.*, MSVC, return other names, and are not supported by
  this design.
- **Unloading libraries.** ``TypeInfo`` points to a ``std::type_info`` owned
  by the library which defines the type. If that library were unloaded, the
  pointer would dangle. PluginPlay never unloads a plugin, and Python never
  unloads an extension module. Copying the name into a ``std::string`` would
  remove the risk, at the cost of an allocation per ``TypeInfo``.
- **Retiring the Demangler.** Once ``TypeInfo`` exists, the first design's
  printing code and Integrals' two error messages (in its UQ drivers) switch
  from ``Demangler::demangle<T>()`` to ``make_type_info<T>().name()``.
  Integrals already depends on PluginPlay, so this adds no dependency.
  Utilities is released on its own, so ``Demangler`` is deprecated there,
  not removed, until no released code uses it.
- **pybind11's registry is not public API.** pybind11 has no public way to
  get the C++ type of a bound class, so the lookup uses
  ``pybind11::detail::get_type_info``, which may change between pybind11
  versions. It is called in one place, the binding of the constructor. If it
  changes, a public accessor should be requested from pybind11.
- **Multiple bound base classes.** ``get_type_info`` throws if a Python class
  derives from more than one bound C++ class. Neither base is *the* C++ type
  of such a class, so ``TypeInfo`` raises an error naming the class, instead
  of picking one or falling back to ``pybind11::object``.
- **Incompatible pybind11 builds.** pybind11 shares its registry only between
  extension modules built against the same version of its internals. Classes
  bound by a plugin built with an incompatible pybind11 are not found, and get
  the ``TypeInfo`` of ``pybind11::object``. Such a plugin can not exchange
  objects with PluginPlay through pybind11 anyway.
- **Values made from Python objects.** With the lookup, an ``AnyValue`` made
  in Python from an object of a bound class could report that class's C++
  type, *e.g.*, ``chemist::Molecule``. It does not: it reports
  ``pybind11::object``, since it still holds the Python object and converts it
  with pybind11 when asked for a C++ value (see :ref:`designv2_any_value`).
  Nothing in PluginPlay needs the bound class's type (`YAGNI`_).

.. _YAGNI: https://nwchemex.github.io/author/principles/yagni/
