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

.. _designv2_module_of:

########
ModuleOf
########

An input of a property type may itself be a module, *e.g.*, the function an
optimizer minimizes (see :ref:`designv2_property_type`). ``ModuleOf<PT>`` is
the type of such an input: it holds a module (see :ref:`designv2_module_class`)
which satisfies the property type ``PT``.

The first design has no such type, and no property type in NWChemEx has a
module as an input.

*****************
Statement of Need
*****************

Some algorithms always need a function, *e.g.*, an optimizer needs the function
it minimizes. If each optimizer module takes the function via PluginPlay's
submodule mechanism, the caller needs to know the submodule name used by each
optimizer module (which is admittedly fine if the module names are consistent).
However, if the function is an input we can avoid the need to require consistent
naming and prevent associated bugs.

While PluginPlay's input mechanism will work without ``ModuleOf``, it would be
somewhat unnatural. In particular, all modules are instances of the same type:
``Module``. Thus, there is no way to enforce that the passed module satisfies
the property type expected by the optimizer. The solution is to introduce what
is effectively a `strong type`_, ``ModuleOf<PT>``, for property type ``PT``.
``ModuleOf<PT>``:

- says which property type the module must satisfy;
- enables PluginPlay to reject passing a module which does not satisfy the
  property type, before the module is run; and
- lets the module's code call the module as it calls a submodule.

**************
Considerations
**************

The considerations are numbered so that discussions can refer to them. All of
them are *(new)*, since the first design has no such type.

MO1. Names the property type *(new)*
   The type of the input says which property type the module must satisfy,
   so the property type of the input documents it, and every module which
   satisfies that property type takes the module the same way.

MO2. Checked when bound *(new)*
   A module which does not satisfy the property type is rejected when the
   input is bound, and the error is reported by the caller which passed it,
   not by the module which runs it.

MO3. Passed as a module *(new)*
   A caller passes a ``Module``, *e.g.*, one of its submodules, and does not
   have to wrap it first.

MO4. Called as a function *(new)*
   The module's code calls the module without naming its property type again,
   since the type of the input already names it.

MO5. Runs where it is called *(new)*
   The module runs on the runtime of the module it is given to, as a submodule
   does (see M12 of :ref:`designv2_module_class`), not on the runtime of the
   caller which passed it.

MO6. A value *(new)*
   It can be held by an ``AnyValue``, *i.e.*, it is copyable and comparable
   (see A1 and A8 of :ref:`designv2_any_value`), and can be printed (see A9).
   Copies are as cheap as copies of a ``Module``, and equality is that of the
   modules, so a constant module compares such inputs by the modules they
   hold (see :ref:`designv2_constant_module`).

MO7. Python parity *(new)*
   Python can pass a module as such an input, and read one, with the same
   checks as C++.

Not required
============

- **A module of another property type.** A module which satisfies another
  property type is wrapped by an adapter (see :ref:`designv2_property_type`),
  not converted.
- **Being changed.** A ``ModuleOf`` holds a ``Module``, which is immutable
  (see M2 of :ref:`designv2_module_class`). Code which needs the module
  configured differently configures it before passing it.

****************
Existing Options
****************

- ``Module`` itself, as the type of the input, is copyable and comparable, but
  does not name the property type (MO1), and a wrong module is found only when
  it is run, deep inside the module which was given it (MO2).
- A function, *e.g.*, ``std::function<double(const Vector&)>``, says what it
  takes and returns, but has no configuration, can not be compared (MO6), and
  does not know the runtime (MO5).

``ModuleOf`` is therefore new.

******
Design
******

``ModuleOf<PT>`` is a small class template which holds one ``Module``. Its data
member is an ordinary private member: there is no reason for PIMPL.

.. code-block:: c++

   template<typename PT>
   struct ClassTraits<ModuleOf<PT>> : CommonTypes {
       using module_type  = Module;
       using runtime_type = typename ClassTraits<Module>::runtime_type;
   };

   template<typename PT>
   class ModuleOf {
   private:
       using traits_type = ClassTraits<ModuleOf<PT>>;

   public:
       // Aliases of the types in traits_type, not repeated here

       ModuleOf(module_type module);                       // MO2, MO3

       const module_type& module() const noexcept;
       ModuleOf with_runtime(runtime_type runtime) const;  // MO5

       template<typename... Args>
       auto operator()(Args&&... args) const;              // MO4

       bool operator==(const ModuleOf& rhs) const;         // MO6
       bool operator!=(const ModuleOf& rhs) const;

   private:
       module_type m_module_;
   };

   template<typename PT>
   std::ostream& operator<<(std::ostream& os, const ModuleOf<PT>& m); // MO6

The constructor throws if the property type of ``module`` is not equal to
``PT::info()`` (MO2). It is not ``explicit``, so a caller passes a ``Module``,
and wrapping the inputs converts it (MO3, see PT4 of
:ref:`designv2_property_type_class`). Wrapping is done by the caller, so an
error is thrown by the caller's ``run_as``.

``operator()`` is ``module().run_as<PT>(args...)`` (MO4). ``with_runtime``
returns a ``ModuleOf`` whose module has the runtime. ``Module::run_as`` calls
it for every input of this type, when it wraps the inputs, so the module runs
where the module it is given to runs (MO5, see :ref:`designv2_module_class`).
Equality and printing are those of the module (MO6).

A field of this type is declared by value, since copies are cheap. An
optimizer, for example, could have the property type:

.. code-block:: c++

   PROPERTY_TYPE_INPUTS(Minimize) {
       using objective_type = pluginplay::ModuleOf<Objective>;
       return pluginplay::declare_input()
         .add_field<objective_type>("Objective")
         .add_field<const Vector&>("Start");
   }

   // In a module which calls an optimizer
   const auto& f = submods.at("f");     // satisfies Objective
   auto x = submods.at("Optimizer").run_as<Minimize>(f, x0);

   // In the optimizer
   const auto& [f, x0] = Minimize::unwrap_inputs(inputs);
   auto y = f(x0);                                 // runs on this runtime

``ModuleOf`` is in the modules layer, since it holds a ``Module``. Property
types are in the layer below (see :ref:`designv2_layers`), but nothing in that
layer knows of ``ModuleOf``: to a property type, it is the type of a field,
like any other. A property type which has such a field is declared outside
PluginPlay, so this does not break LA1.

Python
======

.. code-block:: python

   import pluginplay as pp

   # In a module which calls an optimizer
   f = submods.at("f")                     # satisfies Objective
   x = submods.at("Optimizer").run_as(Minimize(), f, x0)

   # In an optimizer written in Python
   (f, x0) = Minimize().unwrap_inputs(inputs)     # f is a pp.Module
   y = f.run_as(Objective(), x0)

Python has no ``ModuleOf``: a ``pp.Module`` is passed for such an input, and a
module written in Python reads one as a ``pp.Module``. The conversions are made
by one pybind11 type caster for ``ModuleOf<PT>``, which is declared with
``ModuleOf``'s Python bindings, for every ``PT``:

- loading accepts a ``pp.Module``, and constructs the ``ModuleOf<PT>``, which
  checks the property type (MO2). A module of the wrong property type
  therefore fails the check of PT11 of :ref:`designv2_property_type_class`,
  and the error is reported by the caller's ``run_as`` (MO7); and
- casting returns the held module as a ``pp.Module``.

A file which exports a property type with such a field includes the header
which declares the caster, as for any pybind11 type caster.
``EXPORT_PROPERTY_TYPE`` is not changed.

A field of a property type declared in Python accepts any object (see FD7 of
:ref:`designv2_field`), so a module passed for it is not checked until it is
run, as for any other value.

**********************
Further Considerations
**********************

- **Modules made from functions.** A ``ModuleOf`` made from a lambda function
  would let module code pass a function which holds data, *e.g.*, an
  objective which holds the system the optimizer does not know about. It needs
  modules made from functions (see
  :ref:`designv2_module_implementation_class`), and is not designed here.
- **Calling without the property type in Python.** ``f.run_as(Objective(),
  x0)`` names the property type again, which MO4 avoids in C++. If a
  ``pp.Module`` passed as such an input were wrapped in a small Python object
  which remembers the property type, the module's code could write ``f(x0)``.
  This is left out until a Python optimizer needs it (`YAGNI`_).

.. _YAGNI: https://nwchemex.github.io/author/principles/yagni/
.. _strong type: https://nwchemex.github.io/author/idioms/strong_type/
