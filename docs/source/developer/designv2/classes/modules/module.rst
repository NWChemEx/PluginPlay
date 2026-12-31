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

.. _designv2_module_class:

######
Module
######

A module is an implementation plus its configuration bindings, *i.e.*, the
modules bound to its submodules and the values bound to its parameters (see
:ref:`designv2_module`). The ``Module`` class models one module. Users, plugins,
etc. run modules and module implementations are only reached through modules
(see :ref:`designv2_module_implementation_class`).

The first design also has a ``Module`` class, which a user changes in place
and then locks.

*****************
Statement of Need
*****************

It is the combination of a module implementation and its configuration which
defines a calculation. Plugin needs a class to model the combination and to
provide the interface used by users, plugins, etc. for inspecting, modifying,
and running the calculation.

**************
Considerations
**************

The considerations are numbered so that discussions can refer to them. Those
marked *(v1)* are met by the first design. Those marked *(new)* are not.

M1. Made from an implementation *(v1)*
   A module is made from a module implementation. It starts with the
   implementation's defaults, *i.e.*, a parameter with a default is bound to
   it, and every submodule is unbound. The keys of default submodules are
   looked up when a module graph is resolved (see MI3 of
   :ref:`designv2_module_implementation_class`).

M2. Immutable *(new)*
   No function changes a module. A change makes a new module (see
   :ref:`designv2_module`). The first design's ``change_input`` and
   ``change_submod`` changed the module in place, so it had to be locked
   before it was shared, and ``unlocked_copy`` made a changeable copy.

M3. Cheap to copy *(new)*
   Modules are copied often. To minimize copy cost, copies of a module share all
   of their parts (see the `copy-on-write idiom`_). The first design copied its
   state and did not share unchanged pieces.

M4. One binding changed *(new)*
   Overlays contain a set of rules, where each rule binds or resets one
   variable of one module (see :ref:`designv2_overlay`). Applying a rule to a
   module, creates a new module which differs from the original module in
   exactly one parameter or submodule binding; all other state is identical and
   still shared with the old module. The new value is validated when it is
   bound (see B3 of :ref:`designv2_binding`). The module also records whether
   the user made the binding, since a driver's overlay does not replace it
   (see OV6 of :ref:`designv2_overlay_class`). Configuration bindings change
   only through overlays (see :ref:`designv2_invariants`), so the module
   resulting from a rule is not part of the user's interface.

M5. Runs as its property type *(v1)*
   A module is run with the arguments of its property type, and returns that
   property type's results, as in the first design's ``run_as``. Running it as
   any other property type is an error, even one it is derived from (see
   :ref:`designv2_property_type`). A module can also be run with a map of
   input bindings, *e.g.*, by Python or by a constant module, as by the first
   design's ``run``.

M6. Ready before it runs *(v1, changed)*
   Before it runs the implementation, a module checks that every input,
   parameter, and submodule is bound. The error names the module and every
   unbound variable, so that a user does not fix several unbound variables
   one at a time. Only the module's own bindings are checked, since a submodule
   checks its own when it is called. Whether a whole calculation is ready is
   known by the module graph (see :ref:`designv2_module_graph`).

M7. Runtime *(new)*
   A module may hold the runtime it runs on. Giving a module another runtime
   makes a new module, which differs only in its runtime. Running a module
   without a runtime is an error. The runtime is not part of the
   configuration: a binding keeps a module without its runtime (see B13 of
   :ref:`designv2_binding`), and equality ignores it (M9). In the first design
   the runtime belonged to the implementation (see MI9 of
   :ref:`designv2_module_implementation_class`).

M8. Inspection *(v1, changed)*
   A module gives its property type, its parameter and submodule bindings,
   the keys of its default submodules, and its description and citations.
   Users never see the implementation itself (see
   :ref:`designv2_module_implementation_class`). The property type is given as
   a ``PropertyTypeInfo``, which a submodule compares when a module is bound
   (see SM4 of :ref:`designv2_submodule`). The first design gave its inputs
   and results as maps, which held both the property type's fields and the
   module's own inputs.

M9. Equality *(v1, changed)*
   Two modules are equal if their implementations are equal (see MI10 of
   :ref:`designv2_module_implementation_class`), and their parameter and
   submodule bindings are equal (see BM7 of :ref:`designv2_binding_map`).
   Their runtimes, and which bindings the user made, are not compared (see
   :ref:`designv2_module`), since neither changes what a module computes.
   Parts which two modules share are equal without being compared, so
   comparing a module with a slightly changed copy only compares what changed.

M10. Safe to share between threads *(v1, changed)*
   Every function of a module is ``const``, and a module holds no mutable
   state, so one module can be read and run on several threads at the same
   time, without locks. Whether the implementation is safe to run at the same
   time is up to its developer (see MI8 of
   :ref:`designv2_module_implementation_class`). The first design guarded its
   state with ``lock``, and kept a cache which runs changed.

M11. Printing *(new)*
   A module can be printed on one line, so that a binding of a submodule can
   print its value (see B12 of :ref:`designv2_binding`).

M12. Modules as inputs *(new)*
   An input may be a module, whose type is ``ModuleOf<PT>`` (see
   :ref:`designv2_module_of`). Such a module runs on the runtime of the module
   it is given to, as a submodule does (see MI13 of
   :ref:`designv2_module_implementation_class`).

M13. Python parity *(v1, changed)*
   Python can do everything with a module that C++ can, with the same meaning.

Not required
============

- **A name.** A module is named by its key in the module manager, or by a
  path in a module graph, not by itself (see :ref:`designv2_module_manager`).
  The first design's ``get_name`` is not used outside PluginPlay. The
  ``set_name`` calls outside PluginPlay name module managers, not modules.
- **An empty module.** An unbound binding already says that no module is
  bound, so a ``Module`` always has an implementation. The first design's
  ``has_module`` is used outside PluginPlay only on submodule requests.
- **Memoization.** ``is_memoizable``, ``turn_on_memoization``,
  ``turn_off_memoization``, ``reset_cache``, ``reset_internal_cache``,
  ``uuid``, ``submod_uuids``, and ``profile_info`` served the first design's
  memoization, which is not part of the second design (see
  :ref:`designv2_module_graph`). Outside PluginPlay, one script turns
  memoization off, and one test compares ``uuid``.
- **Locking.** ``lock``, ``locked``, and ``unlocked_copy`` are not needed by
  immutable modules (M2). ``unlocked_copy`` is used outside PluginPlay only by
  Integrals' tests.
- **Knowing whether it is a driver.** Drivers are designed in the
  configuration layer, and ``Module`` can not know of them (see LA1 of
  :ref:`designv2_layers`). The first design's ``is_driver`` is used only by
  SCF's tests, and is designed with drivers (see :ref:`designv2_driver`).
- **Several property types.** ``property_types`` and ``add_property_type``
  are replaced by one property type (see MI1 of
  :ref:`designv2_module_implementation_class`).
- **Whether the calculation is ready.** ``ready``, ``list_not_ready``, and
  ``module_graph`` are not used outside PluginPlay, and belong to the module
  graph (M6).
- **Hashing and serialization.** As for ``AnyValue`` (see
  :ref:`designv2_any_value`).

****************
Existing Options
****************

- The first design's ``Module`` is changed in place (M2), copies its state
  (M3), holds memoization data, and runs on the runtime of its implementation
  (M7). It is a PIMPL class, for no reason the `PIMPL idiom`_ page names.
- A function, *e.g.*, a ``std::function``, is cheap to copy and can be run,
  but has no configuration, and can not be compared.

The interface which is used outside PluginPlay is kept: ``run_as``, ``run``,
``submods``, ``description``, ``citations``, and equality. Outside
PluginPlay, about 300 calls change a module with ``change_input`` or
``change_submod``, mostly through the module manager. Those which configure a
module become overlays (see :ref:`designv2_overlay`). The first design's
``inputs`` is replaced by ``parameters`` and the fields of ``property_type``.
Code which used ``submods().at(name).value()`` to get a module drops the
``.value()`` (see BM9 of :ref:`designv2_binding_map`).

******
Design
******

``Module`` is a value class. Its configuration is held in one immutable
``State``, which copies share (M3). This is the copy-on-write idiom, not PIMPL:
``State`` is defined in the header. The runtime is held beside the ``State``,
so that changing it copies nothing else (M7).

.. code-block:: c++

   template<>
   struct ClassTraits<Module> : CommonTypes {
       using implementation_traits    = ClassTraits<ModuleBase>;
       using const_implementation_ptr = std::shared_ptr<const ModuleBase>;
       using info_type     = typename implementation_traits::info_type;
       using input_map     = typename implementation_traits::input_map;
       using result_map    = typename implementation_traits::result_map;
       using parameter_map = typename implementation_traits::parameter_map;
       using submodule_map = typename implementation_traits::submodule_map;
       using default_map   = typename implementation_traits::default_map;
       using name_set      = std::set<string_type>;
       using citation_list = typename implementation_traits::citation_list;
       using runtime_type  = typename implementation_traits::runtime_type;
   };

   class Module {
   private:
       using traits_type = ClassTraits<Module>;

   public:
       // Aliases of the types in traits_type, not repeated here

       explicit Module(const_implementation_ptr implementation); // M1
       // Copying and moving are the compiler's (M3)

       const info_type& property_type() const noexcept;      // M8
       const parameter_map& parameters() const noexcept;     // M8
       const submodule_map& submods() const noexcept;        // M8
       const default_map& default_submods() const noexcept;  // M8
       const string_type& description() const noexcept;      // M8
       const citation_list& citations() const noexcept;      // M8

       bool has_runtime() const noexcept;                    // M7
       const runtime_type& runtime() const;                  // M7
       Module with_runtime(runtime_type runtime) const;      // M7

       template<typename PT, typename... Args>
       auto run_as(Args&&... args) const;                    // M5, M6, M12
       result_map run(const input_map& inputs) const;        // M5, M6

       bool operator==(const Module& rhs) const;             // M9
       bool operator!=(const Module& rhs) const;

   private:
       struct State {
           const_implementation_ptr implementation;
           parameter_map parameters;
           submodule_map submods;
           name_set user_bindings;                           // M4
       };

       // M4
       friend Module detail_::with_parameter(const Module& module,
                                             const string_type& name,
                                             AnyValue value, bool by_user);
       friend Module detail_::with_submodule(const Module& module,
                                             const string_type& name,
                                             Module value, bool by_user);
       friend Module detail_::reset_binding(const Module& module,
                                            const string_type& name,
                                            bool by_user);
       friend bool detail_::made_by_user(const Module& module,
                                         const string_type& name);
       friend class detail_::BoundValue<Module>;             // M7

       std::shared_ptr<const State> m_state_;                // M3
       std::optional<runtime_type> m_runtime_;               // M7
   };

   std::ostream& operator<<(std::ostream& os, const Module& m); // M11

The constructor throws if ``implementation`` is null, or was not made by
``make_implementation`` (see MI4 of
:ref:`designv2_module_implementation_class`). It copies the implementation's
parameter bindings, which hold the defaults, and its unbound submodule
bindings (M1). No binding is marked as the user's. Developers do not call it:
the module manager makes a module for each implementation it registers, and
tests can write ``Module(make_implementation<MyModule>())``. A moved-from
module may only be assigned to or destroyed.

``property_type``, ``default_submods``, ``description``, and ``citations``
return those of the implementation. ``parameters`` and ``submods`` return the
module's bindings. ``user_bindings`` holds the declared names of the bindings
the user made. ``submods().at(name)`` is the module bound to a submodule,
and ``submods().binding(name)`` its binding (see BM9 of
:ref:`designv2_binding_map`).

Running a Module
================

``run_as<PT>`` is the call a developer writes:

#. It throws if ``PT::info()`` is not equal to ``property_type()``. The error
   names both property types (M5).
#. It wraps the arguments with ``PT::wrap_inputs``, which converts them and
   does not copy inputs passed by reference (see PT4 and PT5 of
   :ref:`designv2_property_type_class`).
#. It gives its runtime to every module passed as an input (M12). It knows
   the C++ types of the fields of ``PT``, so it finds the inputs of type
   ``ModuleOf`` at compile time, and binds each again to
   ``value.with_runtime(runtime())`` (see :ref:`designv2_module_of`). The map
   was just made by wrapping, so no other input is copied.
#. It calls ``run``, and unwraps the results with ``PT::unwrap_results``,
   which moves them out of the map (see PT8 of
   :ref:`designv2_property_type_class`). As in the first design, a property
   type with one result returns that result, and one with several returns a
   tuple.

``run`` is the type-erased call:

#. It throws if the module has no runtime (M7).
#. It throws if ``inputs`` does not hold exactly the inputs of the property
   type, or if any input, parameter, or submodule is unbound (M6). The error
   names the implementation's class and the property type, and lists every
   unbound variable.
#. It calls the implementation's ``run`` with ``inputs``, the module's
   parameters and submodules, and its runtime. The implementation gives the
   runtime to the submodules (see
   :ref:`designv2_module_implementation_class`).

``run`` passes ``inputs`` on as they are. Code which builds the map itself,
*e.g.*, the Python bindings, gives the runtime to modules passed as inputs, as
``run_as`` does. A constant module which passes a call on passes the map it
was given, whose modules already have the runtime.

Neither function catches the exceptions of the implementation.

The Runtime
===========

``with_runtime`` returns a copy of the module, which shares its ``State`` and
holds ``runtime``. ``has_runtime`` says whether a module holds a runtime, and
``runtime`` returns it, or throws if there is none. The module manager gives
its runtime to the modules it returns (see :ref:`designv2_module_manager`).

``detail_::BoundValue<Module>::make`` binds a module without its runtime (see
B13 of :ref:`designv2_binding`). It is a friend, so that dropping the runtime
is not part of the user's interface.

Changing One Binding
====================

The primitives of M4 are free functions in ``detail_``:

.. code-block:: c++

   namespace detail_ {

   Module with_parameter(const Module& module, const string_type& name,
                         AnyValue value, bool by_user);
   Module with_submodule(const Module& module, const string_type& name,
                         Module value, bool by_user);
   Module reset_binding(const Module& module, const string_type& name,
                        bool by_user);
   bool made_by_user(const Module& module, const string_type& name);

   } // namespace detail_

Each of the first three returns a new module with a new ``State``. The new
``State`` shares the implementation, copies the two maps and the set, and
changes one binding with ``Binding::change``, which validates the value (see
B3 of :ref:`designv2_binding`, PD4 of :ref:`designv2_parameter`, and SM4 of
:ref:`designv2_submodule`), or replaces it with a copy of the
implementation's binding. Copying a
map copies a few pointers per binding (see BM6 of
:ref:`designv2_binding_map`). The new module keeps the runtime of ``module``.
``with_parameter`` throws if ``name`` is not a parameter, ``with_submodule``
if it is not a submodule, and ``reset_binding``, which resets either to the
implementation's binding, *i.e.*, to its default or to unbound, if it is
neither (see OV7 of :ref:`designv2_overlay_class`). Each marks the binding as
the user's if ``by_user`` is true, and clears the mark otherwise.
``made_by_user`` says whether the binding of ``name`` is marked. Overlays call
these functions.

Equality and Printing
=====================

Two modules which share their ``State`` are equal. Otherwise, ``operator==``
compares the implementations with ``ModuleBase::operator==``, and then the
parameter and submodule bindings with ``BindingMap::operator==``. Bindings
which share a value, or a module, are equal without comparing it (see B9 of
:ref:`designv2_binding`), so only what differs is compared (M9). The runtimes,
and the marks of the user's bindings, are not compared.

``operator<<`` prints the name of the implementation's class and the name of
the property type, *e.g.*, ``Iterate (Solve)``. For an implementation written
in Python, the class is the Python class (see MI12 of
:ref:`designv2_module_implementation_class`).

Python
======

.. code-block:: python

   import pluginplay as pp

   mod = mm.at("A Module")                       # a pp.Module
   mod = mod.with_runtime(rt)
   result = mod.run_as(APropertyType(), input1, input2)

   mod.property_type()                      # a pp.PropertyTypeInfo
   mod.parameters().at("Threshold")
   mod.submods().at("A Submodule")          # a pp.Module
   mod == other
   print(mod)                               # A Module (APropertyType)

   mod = pp.Module(MyModule())              # from an implementation

``run_as`` takes a property type object, as in the first design, wraps the
arguments with it (see PT11 of :ref:`designv2_property_type_class`), gives its
runtime to every argument which is a ``pp.Module`` (M12), and calls ``run``.
Like ``run_as`` in C++, it returns the result itself if the property type has
one result, and a tuple otherwise. ``pp.Module(impl)`` makes the
implementation with ``make_implementation``.

The primitives of M4 are not exported. Python changes modules with overlays,
as C++ does.

**********************
Further Considerations
**********************

- **Who may change one binding.** M4 keeps the primitives in ``detail_``,
  so that configuration bindings change only through overlays. Module code
  which needs a module configured with data, *e.g.*, an objective which holds
  the system an optimizer does not know about, then applies an overlay, or
  binds a constant module. If that proves awkward, the primitives could
  become public members, *e.g.*, ``with_parameter``, at the price of the
  invariant. This is settled with drivers and overlays (see
  :ref:`designv2_driver` and :ref:`designv2_overlay`).
- **Where an error happened.** Errors name the implementation's class and the
  property type, not where the module is in the calculation, since a module
  does not know where it is bound. The module graph can add the path (see
  :ref:`designv2_module_graph`).

.. _copy-on-write idiom: https://nwchemex.github.io/author/idioms/copy_on_write/
.. _PIMPL idiom: https://nwchemex.github.io/author/idioms/pimpl/
