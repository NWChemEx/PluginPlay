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
.. _designv2_module_implementation_class:

#####################
Module Implementation
#####################

A module implementation is the developer's code and includes
(see :ref:`designv2_module_implementation`):

- the module's provenance (description and citations),
- the module's interface (the property type),
- the module's configuration (the parameters and submodules), and
- the algorithm which computes the result bindings.

Module implementations live in classes defined by the user and are not
directly visible to PluginPlay. Instead, module implementations derive from the
``ModuleBase`` class which defines the interface PluginPlay needs to manage
the module. PluginPlay users never see a ``ModuleBase``. They work with
``Module`` objects, which include the module implementation and its
configuration bindings (see :ref:`designv2_module`).

The first design uses a similar separation of concerns, and the common base
class was also called ``ModuleBase``.

*****************
Statement of Need
*****************

Developers need one place to say what a module needs and what it computes,
without knowing how the module will be configured or who will call it. To ease
development, this place should be accessible from both C++ and Python. To
ensure the module can be configured and run, PluginPlay needs to:

- know what a module declares **before** the module runs;
- rely on the declarations not changing; and
- be able to run the implementation with a controlled configuration.

**************
Considerations
**************

The considerations are numbered so that discussions can refer to them. Those
marked *(v1)* are met by the first design. Those marked *(new)* are not.

MI1. Exactly one property type *(new)*
   An implementation satisfies exactly one property type (see P7 of
   :ref:`designv2_statement_of_need`). Declaring a second, or not declaring
   any, is an error. Not obeying MI1 is reported as an error when the
   implementation is made, not when it is run. The first design allowed any
   number of property types.

MI2. Declares parameters and submodules *(v1)*
   The constructor declares the parameters and submodules, including their
   descriptions and checks. A parameter and a submodule can not have the same
   name, ignoring case, since a path could not tell them apart (see
   :ref:`designv2_path_class`).

MI3. Defaults *(v1, changed)*
   Any parameter or submodule may have a default. The default of a parameter
   is a value, and is validated like any other value (see B3 of
   :ref:`designv2_binding`). The default of a submodule is the key the module
   will have when it is loaded into the module manager. The key is only looked
   up when a module graph is resolved, meaning a module need not be loaded
   when the implementation is made. In the first design only drivers could
   name default submodules.

MI4. Fixed once made *(new)*
   Every module made from an implementation shares it, so nothing can be
   declared after the constructor returns. In the first design anyone holding
   the implementation could change its inputs, results, and submodules which
   could lead to surprising results.

MI5. Separate inputs, parameters, and submodules *(new)*
   The developer's function is given the input bindings, the parameter
   bindings, and the submodules separately. The first design merged the
   inputs and the parameters into one map, which could have led to subtle bugs
   if a parameter and an input had the same name.

MI6. Passed by reference *(new)*
   The three maps are passed as read-only references. Copying the input
   bindings would deep copy every object the caller passed by reference (see
   B6 of :ref:`designv2_binding`). The first design passed its maps by value.

MI7. Results are checked *(new)*
   An implementation must bind every result of its property type (see FD1 of
   :ref:`designv2_field`). If it does not, the error names the module and the
   missing result(s), rather than an error appearing later in the call stack.

MI8. Safe to run at the same time *(v1, changed)*
   Different modules can share an implementation. Requiring the implementations
   to be fixed after construction makes it easier to run these modules in
   parallel. Additionally, the developer's function is ``const``, as
   in the first design. If the developer chooses to include data members in
   the class which are ``mutable``, it is the developer's responsibility to
   ensure thread safety. A similar situation applies to module implementations
   written in Python where the ``const`` is not enforced.

MI9. Runtime *(v1, changed)*
   An implementation is given the ParallelZone runtime to run on each time it
   is run. The runtime belongs to the ``Module`` (see :ref:`designv2_module`),
   not to the implementation, so modules which share an implementation can run
   on different runtimes, even at the same time (MI8). In the first design the
   module manager sets the runtime of each implementation, which then uses it
   for every run.

MI10. Equality *(v1, changed)*
   PluginPlay compares implementations when it compares modules (see
   :ref:`designv2_module`). Two implementations are equal if they are objects
   of the same class. An implementation whose constructor takes arguments can
   differ from another object of its class, so its developer must say when two
   of them are equal. The first design also compared all of the declarations,
   but because of (MI4) this is not necessary in the new design. The runtime
   is not part of the implementation, and modules are equal whatever their
   runtimes (see :ref:`designv2_module`).

MI11. Documentation *(v1)*
   An implementation may have a description and a list of citations.

MI12. Python parity *(v1, changed)*
   Modules can be implemented in Python, and can do everything a C++
   implementation can. Equality of Python module implementations is based on
   their Python classes (and optionally the ``are_equal_`` hook). Even though
   C++ sees all Python implementations as being objects of the same class, the
   bindings ensure the comparison uses the Python types.

MI13. Submodules know the runtime *(new)*
   Usually a submodule runs on the runtime of the module calling it. This should
   be the default and should be accomplishable without the module having to
   pass the runtime to the submodule. Optionally, a module can run a submodule
   on a different runtime,  which everything below the submodule then uses too.

Not required
============

- **Bindings other than defaults.** They belong to the ``Module``.
- **Checking inputs, parameters, and submodules are bound.**. ``Module`` checks
  that every input parameter, and submodule is bound before it runs the
  implementation, since it holds the bindings (see
  :ref:`designv2_module_class`).
- **Configuring other modules.** Only drivers do so. A driver implementation
  derives from ``ModuleBase``, and is designed in the configuration layer (see
  :ref:`designv2_driver`). ``ModuleBase`` knows nothing of drivers (see LA1 of
  :ref:`designv2_layers`).
- **Additional results.** The first design's ``add_result`` lets a module
  return more than its property type says. No module did so, and no caller could
  rely on it without knowing the implementation. It was therefore removed from
  the new design.
- **An internal cache.** No module used the first design's ``get_cache``.
  State which is kept between calls is an input and a result (see P3 of
  :ref:`designv2_statement_of_need`), and saving results is what constant
  modules are for.
- **Serialization.** As for ``AnyValue``.

****************
Existing Options
****************

- The first design's ``ModuleBase`` could be changed by anyone after it is made
  (MI4), merged the inputs and parameters (MI5), and held what memoization
  needed. It also holds the runtime, so every module made from it used the same
  one (MI9). Its ``not_shareable`` was used to tell the module manager that two
  objects of the class could differ (MI10).
- A function, *e.g.*, a ``std::function``, can be run, but declares nothing.

``ModuleBase`` is kept, with the interface developers use:
``satisfies_property_type``, ``add_submodule``, ``description``,
``citation``, ``results``, ``run_``, and the macros. The first design's
``add_input`` is renamed to ``add_parameter`` (see
:ref:`designv2_parameter`), and its ``get_runtime`` is replaced by an argument
of ``run_`` (MI9).

******
Design
******

``ModuleBase`` is an abstract base class. It follows the `NVI idiom`_: users
of the class call public functions, and developers override private ones. Its
data members are ordinary private members, since there is no reason for
PIMPL.

.. code-block:: c++

   template<>
   struct ClassTraits<ModuleBase> : CommonTypes {
       using rtti_type      = TypeInfo;
       using info_type      = PropertyTypeInfo;
       using const_info_ptr = std::shared_ptr<const info_type>;
       using input_map      = BindingMap<Field>;
       using result_map     = BindingMap<Field>;
       using parameter_map  = BindingMap<Parameter>;
       using submodule_map  = BindingMap<Submodule>;
       using default_map    = std::map<string_type, string_type>;
       using citation_list  = std::vector<string_type>;
       using runtime_type   = parallelzone::runtime::RuntimeView;
   };

   class ModuleBase {
   private:
       using traits_type = ClassTraits<ModuleBase>;

   public:
       // Aliases of the types in traits_type, not repeated here

       ModuleBase(const ModuleBase&)            = delete;
       ModuleBase& operator=(const ModuleBase&) = delete;
       virtual ~ModuleBase()                    = default;

       rtti_type type() const noexcept;                         // MI10
       const info_type& property_type() const noexcept;         // MI1
       const parameter_map& parameters() const noexcept;        // MI2, MI3
       const submodule_map& submods() const noexcept;           // MI2
       const default_map& default_submods() const noexcept;     // MI3
       const string_type& description() const noexcept;         // MI11
       const citation_list& citations() const noexcept;         // MI11

       result_map run(const input_map& inputs,
                      const parameter_map& params,
                      const submodule_map& submods,
                      const runtime_type& runtime) const;       // MI5 to MI9

       bool operator==(const ModuleBase& rhs) const noexcept;   // MI10
       bool operator!=(const ModuleBase& rhs) const noexcept;

   protected:
       ModuleBase() = default;

       // For the constructor of the derived class
       template<typename PT>
       void satisfies_property_type();                          // MI1
       template<typename T>
       detail_::ParameterBuilder<T> add_parameter(string_type name); // MI2
       template<typename PT>
       detail_::SubmoduleBuilder add_submodule(string_type name);    // MI2
       void description(string_type desc);                      // MI11
       void citation(string_type cite);                         // MI11

   private:
       virtual result_map run_(const input_map& inputs,
                               const parameter_map& params,
                               const submodule_map& submods,         // MI13
                               const runtime_type& runtime) const = 0;
       virtual bool is_equal_(const ModuleBase& rhs) const noexcept; // MI10

       friend std::shared_ptr<const ModuleBase> make_implementation(
         std::shared_ptr<ModuleBase> module);

       const_info_ptr m_property_type_;
       parameter_map m_parameters_;       // bound only if there is a default
       submodule_map m_submods_;          // never bound
       default_map m_default_submods_;    // name of the submodule to key
       string_type m_description_;        // empty if not set
       citation_list m_citations_;
       bool m_is_fixed_ = false;          // MI4
   };

``run`` gives the runtime to the submodules (see `Calling Submodules`_), calls
``run_``, checks that each result of the property type is in the map ``run_``
returned and is bound (MI7), and returns the map. Exceptions thrown by
``run_`` are not caught.

``submods`` declares the submodules, but binds none of them. The defaults are
in ``default_submods``, by the name of the submodule, because no module exists
when the implementation is made (MI3). Resolving a module graph looks up the
key of each unbound submodule which has one (see
:ref:`designv2_module_graph`).

Two implementations are equal if ``type`` is the same for both, and
``is_equal_`` returns true (MI10). ``type`` is the ``TypeInfo`` of the derived
class. ``is_equal_`` returns true unless it is overridden, and is only called
with an object of the same class, so an override can cast ``rhs`` with
``static_cast``.

Making an Implementation
========================

The constructor of ``ModuleBase`` runs before that of the derived class, so it
can not check what the derived class declares, or know when it is finished.
Implementations are therefore made by a function:

.. code-block:: c++

   std::shared_ptr<const ModuleBase> make_implementation(
     std::shared_ptr<ModuleBase> module);

   template<typename T>
   std::shared_ptr<const ModuleBase> make_implementation();

The second form constructs a ``T``, and calls the first (``T`` being the
type of the developer's module implementation). The first form throws
if ``module`` is null, or satisfies no property type (MI1), and otherwise
marks the implementation as fixed (MI4). After that, every function which
declares something throws (mainly an issue for Python as the corresponding C++
functions are protected and not ``const``).

If ``module`` is already fixed, ``make_implementation`` returns it. The same
object can therefore be registered under several keys, and in several module
managers, even if their runtimes differ (MI9).

Developers do not call ``make_implementation``. The module manager does, when
an implementation is registered (see :ref:`designv2_module_manager`).

Declaring Parameters and Submodules
===================================

``add_parameter<T>`` and ``add_submodule<PT>`` make the declaration, add it to
``parameters`` or ``submods``, and return an object which completes it:

.. code-block:: c++

   namespace detail_ {

   template<typename T>
   class ParameterBuilder {
   public:
       using string_type      = typename Parameter::string_type;
       using typed_check_type = std::function<bool(const T&)>;

       ParameterBuilder& set_description(string_type desc);
       ParameterBuilder& set_default(T value);
       ParameterBuilder& add_check(typed_check_type check, string_type desc);
       template<typename U>
       ParameterBuilder& add_check(bounds_checking::CompareTo<T, U> check,
                                   string_type desc = "");
       ParameterBuilder& add_check(bounds_checking::InRange<T> check,
                                   string_type desc = "");

   private:
       std::shared_ptr<Parameter> m_parameter_;
       ModuleBase* m_module_;                     // never null
   };

   class SubmoduleBuilder {
   public:
       using string_type = typename Submodule::string_type;

       SubmoduleBuilder& set_description(string_type desc);
       SubmoduleBuilder& set_default(string_type key);

   private:
       std::shared_ptr<Submodule> m_submodule_;
       ModuleBase* m_module_;                     // never null
   };

   } // namespace detail_

The builders are needed because a declaration and its default are kept in
different places. Descriptions and checks are written to the ``Parameter`` or
``Submodule``. Defaults are written to the implementation, *i.e.*, to the
parameter's ``Binding``, or to ``default_submods``. Everyone else holds the
declaration as a pointer to ``const``.

- ``ParameterBuilder::set_default`` takes a ``T``, so a default of the wrong
  type is a compile error. The value is bound with ``Binding::change``, which
  validates it.
- ``ParameterBuilder::add_check`` validates the default again, if there is
  one, so it does not matter which is given first. A typed check is stored as
  a ``Parameter::check_type`` which calls it with ``any_cast<const T&>``.
- ``SubmoduleBuilder::set_default`` throws if the key is empty. Whether the
  key exists, and names a module with the right property type, is only known
  when a module graph is resolved.

Developers call the builders' functions, but never name their classes, so
they are in ``detail_`` and have no ``ClassTraits`` specialization.

Calling Submodules
==================

A ``Module`` can hold the runtime it runs on. ``with_runtime`` returns a new
module, which differs only in its runtime, and ``run_as`` runs the module on
the runtime it holds. Both are designed with ``Module`` (see
:ref:`designv2_module_class`).

Before ``run`` calls ``run_``, it copies the map of submodule bindings, and
gives every module in the copy the runtime of this run (MI13). Looking up a
submodule in the map gives the ``Module`` itself (see BM9 of
:ref:`designv2_binding_map`). A module's code therefore calls its submodules
without mentioning the runtime, and uses ``with_runtime`` to change it:

.. code-block:: c++

   const auto& f = submods.at("f");          // a Module

   auto a = f.run_as<Evaluate>(problem, x);  // on the module's runtime

   auto f_on_part = f.with_runtime(part);    // part is a RuntimeView
   auto b         = f_on_part.run_as<Evaluate>(problem, x);

In the second call ``f`` runs on ``part``. Running it gives ``part`` to the
submodules of ``f`` in turn, so everything below ``f`` also runs on ``part``,
unless a module says otherwise.

- **Bound modules have no runtime.** A binding keeps a module without its
  runtime, since the runtime is not part of the configuration (see
  :ref:`designv2_binding`). A submodule therefore runs on its caller's runtime,
  or on one its caller chose with ``with_runtime``. A module which was given a
  runtime before it was bound can not run on processes its caller did not
  choose, and bindings which compare equal also run the same way.
- **Runs do not affect each other.** Each run changes its own copy of the map,
  and never the module it belongs to, so one module can run on several
  runtimes at the same time (MI8).
- **The copy is cheap.** It is made once per run, and only for the module's own
  submodules. Copies of a module share its parts, and copies of a
  ``RuntimeView`` share one state.

The runtime is not an argument of ``run_as``, where it could not be told apart
from an input of the property type.

A module can also be given as an input, *e.g.*, the objective of an optimizer
(see :ref:`designv2_property_type`). Such an input has the type
``ModuleOf<PT>`` (see :ref:`designv2_module_of`), which holds a ``Module`` and
checks that it satisfies ``PT``.
These modules are given the same runtime as the submodules, so a module given as
an input runs where the submodules do. ``Module::run_as`` gives it to them when
it binds the inputs, so that no other input is copied (see
:ref:`designv2_module_class`). The module came from the caller, so the module
graph has already seen it if it is one of the caller's submodules.

Writing a Module
================

The macros of the first design are kept. ``MODULE_RUN`` defines the variables
``inputs``, ``params``, ``submods``, and ``runtime``, and marks them
``[[maybe_unused]]``, since few modules use all four. ``params`` (MI5) and
``runtime`` (MI9) are new.

.. code-block:: c++

   DECLARE_MODULE(Iterate);     // in the header

   MODULE_CTOR(Iterate) {
       description("Iterates to self-consistency");
       satisfies_property_type<Solve>();

       add_parameter<double>("Tolerance")
         .set_description("Stop when x changes by less than this")
         .set_default(1.0e-6)
         .add_check(pluginplay::bounds_checking::GreaterThan<double>(0.0));

       add_submodule<Guess>("Guess").set_default("Zero guess");
       add_submodule<Evaluate>("f").set_description("The function");
   }

   MODULE_RUN(Iterate) {
       const auto& [problem] = Solve::unwrap_inputs(inputs);
       const auto tolerance  = params.at("Tolerance").value<double>();

       auto x      = submods.at("Guess").run_as<Guess>(problem);
       auto change = tolerance;
       while(change >= tolerance) {
           auto new_x = submods.at("f").run_as<Evaluate>(problem, x);
           change     = distance(new_x, x);
           x          = new_x;
       }
       return Solve::wrap_results(x);
   }

To move a module from the first design, rename ``add_input`` to
``add_parameter``, read the module's parameters from ``params`` instead of
``inputs``, and replace ``get_runtime()`` with ``runtime``. The few modules
which use ``submods.at(name).value()`` to get a ``Module`` drop the
``.value()``, and those which bind a value with ``at(name).change(value)`` use
``binding(name).change(value)``. ``MODULE_CTOR`` no longer needs to pass
``this`` to ``ModuleBase``.

Python
======

.. code-block:: python

   import pluginplay as pp

   class Iterate(pp.ModuleBase):
       def __init__(self):
           pp.ModuleBase.__init__(self)
           self.description("Iterates to self-consistency")
           self.satisfies_property_type(Solve())
           self.add_parameter("Tolerance").set_default(1.0e-6)
           self.add_submodule(Guess(), "Guess").set_default("Zero guess")
           self.add_submodule(Evaluate(), "f")

       def run_(self, inputs, params, submods):
           (problem,) = Solve().unwrap_inputs(inputs)
           tolerance = params.at("Tolerance").value()
           x = submods.at("Guess").run_as(Guess(), problem)
           ...
           return Solve().wrap_results(x)

``run_`` declares only the arguments it uses, in any order, and PluginPlay
passes them by name. The example does not use the runtime, so it does not
declare it. A module which needs only its inputs and the runtime would have:

.. code-block:: python

       def run_(self, inputs, runtime):
           runtime.logger().info("Running")
           ...

The names are ``inputs``, ``params``, ``submods``, and ``runtime``. They are
read from the signature of ``run_`` once, when the implementation is made. Any
other argument without a default is an error, which names the argument, so a
misspelled name is found before the module is run. A ``run_`` which takes
``**kwargs`` is given all four. Should ``run_`` be given something new in the
future, existing Python modules will not have to change.

Submodules are called as in C++, *e.g.*,
``submods.at("f").run_as(Evaluate(), problem, x)`` or
``submods.at("f").with_runtime(part).run_as(Evaluate(), problem, x)``.

``pp.ModuleBase`` overrides ``is_equal_`` to compare the Python classes of the
two objects (MI12). A Python class whose objects can differ defines
``is_equal_(self, rhs)``, which is called if the classes are the same.
PluginPlay keeps the Python object alive as long as the implementation is in
use.

Everything a C++ implementation can read is also exported, *e.g.*,
``parameters``, ``submods``, and ``default_submods``.

**********************
Further Considerations
**********************

- **The runtime of the first call.** The module a user runs has no caller to
  give it a runtime. The module manager can use ``with_runtime`` to give its
  runtime to the modules it returns, so that ``mm.at(key).run_as`` works as in
  the first design. Such a module loses that runtime if it is bound as a
  submodule (see `Calling Submodules`_). Alternatively, the module graph gives
  its root module the runtime when the graph is made. This is settled with the
  module graph and the module manager (see :ref:`designv2_module_graph` and
  :ref:`designv2_module_manager`).
- **Constant modules and the runtime.** A constant module compares input
  bindings, not runtimes, but a stored result may belong to the runtime it was
  computed on, *e.g.*, a distributed tensor. Whether it can be returned on
  another runtime is settled with constant modules (see
  :ref:`designv2_constant_module`).
- **Unbinding a submodule which has a default.** An overlay can unbind a
  variable. An unbound parameter stays unbound, since a module starts with a
  copy of the defaults. An unbound submodule can not be told apart from one
  which was never bound, so resolving would bind its default again. This is
  settled with overlays (see :ref:`designv2_overlay`).
- **Modules made from functions.** The first design makes modules from lambda
  functions, mostly for tests. Such an implementation can derive from
  ``ModuleBase``, with an ``is_equal_`` which compares the addresses of the
  objects, since functions can not be compared. It is not designed here.

.. _NVI idiom: https://nwchemex.github.io/author/idioms/nvi/
