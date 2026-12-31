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

.. _designv2_overlay_class:

#######
Overlay
#######

An overlay is an ordered list of rules, each of which binds the variables a
path names to a value (see :ref:`designv2_overlay`). Applying an overlay to a
module makes a new module. The ``Overlay`` class holds the rules, and applies
them.

The first design has no overlays. It changes one binding of one module in
place, with ``change_input`` and ``change_submod``.

*****************
Statement of Need
*****************

Configuration bindings change only through overlays (see
:ref:`designv2_invariants`). The user, plugins, and drivers all change
modules they did not write, often several levels below the module they hold,
and they do so at different times: a plugin when one of its variants is looked
up, a driver when a module graph is resolved or when it runs, and the user
whenever they like. They also have different importance, so a binding made by
one must not be replaced by a less important one (see
:ref:`designv2_variables_and_bindings`). PluginPlay therefore needs one class
which holds a change to a module, as a value which can be stored, shown, and
applied later, and one algorithm which applies it.

**************
Considerations
**************

The considerations are numbered so that discussions can refer to them. The
first design has no overlays, so all of them are marked *(new)*.

OV1. Ordered rules *(new)*
   An overlay is a list of rules, which are applied in order. When two rules
   bind the same variable, the last one applied wins.

OV2. What a rule binds *(new)*
   A rule's path names parameters or submodules (see
   :ref:`designv2_path_class`), and its value is one of:

   - for a parameter, a value of the parameter's type;
   - for a submodule, a module;
   - for a submodule, the key of a module in the module manager;
   - for a submodule, a wrap of the module bound to it (OV8); or
   - for either, a reset, which gives the variable back the
     implementation's binding (OV7).

   Plugins and drivers can not hold the modules of the module manager, so
   they bind a module by its key. Only the module manager can look a key up,
   so it replaces each key with the module it names before it applies the
   overlay, when the module graph is resolved, so that later changes to that
   module reach the submodule (see :ref:`designv2_module_manager`). An
   overlay applied outside the module manager can not bind by key.

OV3. Matches the module before the overlay *(new)*
   Every rule's path is matched against the module the overlay is applied to,
   not against what earlier rules made, so a rule never matches what another
   rule of the same overlay inserted (see :ref:`designv2_overlay`). A path
   names the variables of modules, not places, so a module bound in several
   places is changed in every place (see :ref:`designv2_path`). A rule which
   binds a submodule replaces everything below it, so the changes other rules
   made below that submodule are dropped there.

OV4. How many variables a path matches *(new)*
   A path without a wildcard must match exactly one variable, or applying the
   overlay is an error. A path with a wildcard may match any number, including
   none (see :ref:`designv2_path`).

OV5. Inactive rules are reported *(new)*
   A rule which changes nothing in the result, *e.g.*, because its path has a
   wildcard and matches nothing, is *inactive*. The rules which are inactive
   are reported, so that the module graph can show them to the user (see
   :ref:`designv2_module_graph`).

OV6. The user's bindings win *(new)*
   A driver's overlay does not change a binding the user made (see
   :ref:`designv2_invariants`). Every other order of importance follows from
   the order in which overlays are applied (see `Order of Importance`_).

OV7. Resetting *(new)*
   Resetting a variable restores the implementations' default binding (see
   M1 of :ref:`designv2_module_class`). A parameter with a default is
   bound to it again, and one without a default stays unbound. Since default
   submodules are given by key, when a submodule
   is reset, the default module is rebound when the module graph is
   resolved (see :ref:`designv2_module_implementation_class`).

OV8. Wrapping *(new)*
   Not all changes to a submodule outright replace the submodule, some seek to
   wrap the submodule. Overlays should be able to wrap an already bound module
   and use the wrapper in place of the original module (see
   :ref:`designv2_overlay`). The original module keeps the changes
   other rules of the overlay made to it (OV3). If the submodule the rule
   targets is unbound, the wrapping module keeps its own binding, *e.g.*, a
   constant module with no fallback (see :ref:`designv2_constant_module_class`).

OV9. All or nothing *(new)*
   Every value is validated when it is bound (see B3 of
   :ref:`designv2_binding`). If a rule fails, applying the overlay throws, and
   the error names the rule that failed. Since modules are immutable, the
   original module remains unchanged anyway.

OV10. A value *(new)*
   An overlay can be copied, compared, and printed, so that a variant can
   store one, and a driver's overlay can be shown to the user before anything
   runs (see :ref:`designv2_driver`). Overlays can be joined, *e.g.*, the
   rules of an outer driver after those of an inner one (see
   :ref:`designv2_operations`).

OV11. Python parity *(new)*
   Python can make, inspect, join, print, and apply overlays, with values
   which are Python objects.

Not required
============

- **Matching what the overlay inserted.** To configure a module bound by an
  overlay, configure it before binding it, or apply a second overlay (OV3).
- **Rules for inputs and results.** Fields are bound by callers and modules
  (see :ref:`designv2_variables_and_bindings`).
- **Rules which depend on values.** A rule binds a fixed value. Choosing the
  value from other bindings is what a driver's ``configure`` does (see
  :ref:`designv2_driver`).
- **Who made each binding.** Only whether the user made a binding is kept
  (OV6). Inspecting a module graph does not report who made a binding (see
  :ref:`designv2_module_graph`).
- **Unbinding a variable which has a default.** No use case so far needs a
  module whose parameter or submodule has a default, but is unbound. A
  variant can bind another value, and a driver which needs the user to choose
  a value checks it, and throws (see :ref:`designv2_driver`).
- **Wrapping with a module named by key.** The wrapping module of a wrap is a
  module (OV2). No use case so far wraps with a module the user configures
  in the module manager (`YAGNI`_).
- **Removing or editing rules.** An overlay is built by adding rules. A
  different overlay is a new overlay.

****************
Existing Options
****************

- The first design's ``change_input`` and ``change_submod`` change one
  binding of one module, in place, by the variable's name. There are no
  paths (OV2), and nothing records who made a binding (OV6).

None of these applies to modules, which are values that share their parts.
The overlay is therefore new.

******
Design
******

A rule's value is a ``std::variant`` of the five kinds of OV2. A module bound
by key is a ``ModuleKey``, a `strong type`_ for a key, so that a key is not
mistaken for a parameter whose type is a string.

.. code-block:: c++

   struct Reset {};                                     // OV7

   class ModuleKey {                                    // OV2
   public:
       explicit ModuleKey(string_type key);
       const string_type& value() const noexcept;
       bool operator==(const ModuleKey& rhs) const noexcept;
   };

   class Wrap {                                         // OV8
   public:
       Wrap(Module wrapper, string_type submodule);
       const Module& wrapper() const noexcept;
       const string_type& submodule() const noexcept;
       bool operator==(const Wrap& rhs) const;
   };

   template<>
   struct ClassTraits<OverlayRule> : CommonTypes {
       using path_type  = Path;
       using value_type =
         std::variant<Reset, AnyValue, Module, ModuleKey, Wrap>;
   };

   struct OverlayRule {
       using path_type  = typename ClassTraits<OverlayRule>::path_type;
       using value_type = typename ClassTraits<OverlayRule>::value_type;

       path_type path;
       value_type value;
   };

``Wrap``'s constructor throws if ``wrapper`` has no submodule named
``submodule``. ``ModuleKey``'s throws if ``key`` is empty. Since each type in
the variant can be compared and printed, ``OverlayRule``, can be too.

.. code-block:: c++

   template<>
   struct ClassTraits<Overlay> : CommonTypes {
       using rule_type = OverlayRule;
       using rule_list = std::vector<OverlayRule>;
   };

   class Overlay {
   private:
       using traits_type = ClassTraits<Overlay>;

   public:
       // Aliases of the types in traits_type, not repeated here

       Overlay() = default;                                  // no rules

       template<typename T>
       Overlay& bind(Path path, T&& value);                  // OV2
       Overlay& bind(Path path, Module module);              // OV2
       Overlay& bind(Path path, ModuleKey key);              // OV2
       Overlay& wrap(Path path, Module wrapper,
                     string_type submodule);                 // OV8
       Overlay& reset(Path path);                            // OV7
       Overlay& append(const Overlay& other);                // OV10

       const rule_list& rules() const noexcept;              // OV10
       size_type size() const noexcept;
       bool empty() const noexcept;

       Module apply_to(const Module& module) const;          // OV6

       bool operator==(const Overlay& rhs) const;            // OV10
       bool operator!=(const Overlay& rhs) const;

   private:
       rule_list m_rules_;
   };

   std::ostream& operator<<(std::ostream& os, const Overlay& o); // OV10

``Overlay`` is a value class with one ordinary member. Its rules are built
with the functions which add one rule each and return the overlay, so that
they can be chained. ``bind<T>`` holds a copy of ``value`` in an
``AnyValue``, as for a parameter; the overloads take a ``Module`` and a
``ModuleKey``. Nothing is validated when a rule is added, since the variables
a path names are only known when the overlay is applied (OV9). ``append``
adds the rules of ``other`` after this overlay's rules (OV1).

Two overlays are equal if they have the same rules, in the same order.
``operator<<`` prints one rule per line, *e.g.*:

.. code-block:: text

   **/Tolerance = 1e-08
   /Preconditioner = key "Jacobi"
   **/Matrix = wrap Logger (Matrix) at "Logged"
   **/Initial guess = reset

``apply_to`` is the user's way to apply an overlay. It applies the overlay as
the user, so the bindings it makes are marked as the user's (OV6), and
returns the new module, or throws (OV9). It throws if a rule binds by key,
since only the module manager can look a key up (OV2). Plugins and drivers do
not call it: PluginPlay applies their overlays, as theirs (see `Applying an
Overlay`_). The module graph and the module manager apply overlays for the
user (see :ref:`designv2_module_graph`), so most users do not call it either,
but a user who holds a module, *e.g.*, in a test, can configure it with it:

.. code-block:: c++

   Overlay overlay;
   overlay.bind("**/Tolerance", 1.0e-8)
       .bind("/Preconditioner", jacobi)
       .wrap("**/Matrix", logger, "Logged")
       .reset("**/Initial guess");

   auto solver2 = overlay.apply_to(solver);  // solver is unchanged

Applying an Overlay
===================

Plugins and drivers apply overlays through PluginPlay, which says who made
the overlay (OV6):

.. code-block:: c++

   namespace detail_ {

   enum class OverlayMaker { plugin, driver, user };

   struct AppliedOverlay {
       Module module;
       std::vector<std::size_t> inactive;  // indices of inactive rules
   };

   AppliedOverlay apply(const Module& module, const Overlay& overlay,
                        OverlayMaker maker);

   } // namespace detail_

``apply_to`` calls ``apply`` with ``OverlayMaker::user``, and returns the
module. ``apply`` is in ``detail_``, so that only PluginPlay says that an
overlay is a plugin's or a driver's. ``apply`` throws if a rule binds by key:
the module manager replaces each ``ModuleKey`` with the module it names
before it calls ``apply`` (OV2).

``apply`` works in two steps. First it finds, for each rule, the variables
its path names in ``module``, as described in
:ref:`designv2_path_class`. ``/`` and ``./`` both name ``module``, since it
is the root of what the overlay is applied to. A path without a wildcard
which names no variable, or several, is an error (OV4). A variable reached by
several paths, *i.e.*, a variable of a module bound in several places, is
found once (OV3). Each variable found is a *target* of the rule.

Then it rebuilds ``module`` from the bottom up. Each module below ``module``
is rebuilt once, however many places it is bound in, and the rebuilt module
is bound in each of those places. Equal modules are the same module (see M9
of :ref:`designv2_module_class`), and copies of a module share their parts,
so this is usually found without comparing values. To rebuild a module, the
modules bound to its submodules are rebuilt first. Then each target of a
rule in the module is bound, in the order of the rules (OV1), with the
primitives of the modules layer (see :ref:`designv2_module_class`):

- a value is bound to the parameter, which validates it;
- a module is bound to the submodule, which checks its property type;
- a wrap binds the wrapping module to the submodule, after binding the
  rebuilt module, if there is one, to the wrapping module's submodule (OV8);
  and
- a reset gives the variable the implementation's binding (OV7).

A module bound by a rule, or as a wrapping module, is not rebuilt, so no rule
reaches into it (OV3). When a rule binds a submodule, the module rebuilt
below it is dropped, with the changes made to it. A rule none of whose
targets is in the result is inactive (OV5).

In pseudocode:

.. code-block:: text

   apply overlay O, made by maker K, to module M -> (module, inactive rules)
      for each rule r of O
         T[r] = the variables of M that r's path names    # OV3, OV4
      return (rebuild M, the rules none of whose targets is in the result)

   rebuild module N -> module          # once per module, however often bound
      R = N
      for each submodule s of N bound to a module X
         bind s to (rebuild X) in R
      for each rule r of O, in order, and each target t of r in N
         if K is a driver and the user made t's binding in R: skip
         bind t to r's value in R      # see the list above
         mark t's binding as made by the user if, and only if, K is the user
      return R

Order of Importance
===================

The order of importance of configuration bindings (see
:ref:`designv2_variables_and_bindings`) follows from when overlays are
applied, since a later binding replaces an earlier one:

#. The developer's defaults are in the module before any overlay.
#. A plugin's overlay is applied when its variant is looked up, *i.e.*, to
   the base module, before anything else is applied to the variant.
#. Drivers' overlays are applied when the module graph is resolved, *i.e.*,
   after the module manager's modules have been looked up. An outer driver's
   rules are applied again after an inner driver's (see
   :ref:`designv2_operations`).
#. The user's overlay on a module graph is applied last, and again after each
   driver's.

The one binding this order gets wrong is the user's binding on a module of
the module manager: drivers' overlays are applied after it. Each binding
therefore records whether the user made it, which only a binding made by
another of the user's rules can replace (OV6):

.. list-table::
   :header-rows: 1
   :widths: 25 35 40

   * - Overlay made by
     - Changes a binding the user made
     - Marks the binding as the user's
   * - The user
     - Yes, the later rule wins
     - Yes
   * - A plugin
     - Yes (see below)
     - No
   * - A driver
     - No, the rule skips it
     - No

A plugin's overlay changes a binding the user made in the base module, so a
variant keeps the bindings its plugin gave it, even if the user changed the
same binding of the base module (see :ref:`designv2_variant`). The user
changes the variant's bindings by changing the variant. A driver's rule
which skips a binding the user made is inactive for that target (OV5).

Changes to Module
=================

Each module records which of its bindings the user made (OV6), and the
primitives which change one binding set or clear the mark (see M4 of
:ref:`designv2_module_class`). The mark is not compared by ``operator==``,
since it does not change what the module computes. The keys of default
submodules stay in the implementation (OV7).

Python
======

.. code-block:: python

   import pluginplay as pp

   overlay = pp.Overlay()
   overlay.bind("**/Tolerance", 1.0e-8) \
          .bind("/Preconditioner", jacobi) \
          .wrap("**/Matrix", logger, "Logged") \
          .reset("**/Initial guess")

   solver2 = overlay.apply_to(solver)
   overlay.rules()                   # a list of pp.OverlayRule
   print(overlay)

``bind`` binds a ``pp.Module`` to a submodule, a ``pp.ModuleKey`` by key, and
any other object to a parameter, which converts it when the overlay is
applied (see PD6 of :ref:`designv2_parameter`). A path may be a ``pp.Path``,
a ``str``, or a list of names (see PA9 of :ref:`designv2_path_class`). A
``pp.OverlayRule`` has ``path`` and ``value``, where ``value`` is
``pp.Reset()``, the value, a ``pp.Module``, a ``pp.ModuleKey``, or a
``pp.Wrap``.

**********************
Further Considerations
**********************

- **Rules from above, below the root.** A module graph applies the rules of
  the user and of outer drivers again to each driver's subtree (see
  :ref:`designv2_operations`). Those rules name variables from the root, so
  the module graph must rebase them to the subtree, and leave out a rule
  without a wildcard which names nothing in that subtree. This is settled
  with the module graph (see :ref:`designv2_module_graph`).
- **Paths through defaults.** A path can not reach below a submodule which
  falls back to its default, since no module is bound there until the module
  graph is resolved, and wrapping such a submodule wraps nothing (OV8). An
  overlay with deep paths, or which wraps a default, must therefore be
  applied after the module graph binds the defaults, *e.g.*, a variant's
  overlay, or the user's change to a module of the module manager. When each
  is applied is settled with variants and the module manager (see
  :ref:`designv2_variant` and :ref:`designv2_module_manager`).
- **Keys bound by drivers.** A driver's overlay is applied while the module
  graph is resolved, so the module manager replaces its keys then (OV2). This
  is settled with drivers and the module manager (see :ref:`designv2_driver`
  and :ref:`designv2_module_manager`).
- **C strings in rules.** ``bind`` holds a C string as a pointer, which
  PD5 converts when the rule is applied (see :ref:`designv2_parameter`), so
  the string must outlive the overlay. String literals do. If this proves
  error prone, ``bind`` could copy a C string into a ``std::string``.
- **Who may apply an overlay.** ``apply_to`` is public, so a plain module
  could apply an overlay to one of its submodules while it runs, which only
  drivers may do (see :ref:`designv2_invariants`). PluginPlay can not prevent
  this, as it can not prevent a module from making modules. This is settled
  with drivers (see :ref:`designv2_driver`).
- **Cost.** Matching a path visits every variable below the module, and
  finding each module once compares modules which do not share their parts.
  Module graphs are small, so neither is expected to matter.

.. _strong type: https://nwchemex.github.io/author/idioms/strong_type/
.. _YAGNI: https://nwchemex.github.io/author/principles/yagni/
