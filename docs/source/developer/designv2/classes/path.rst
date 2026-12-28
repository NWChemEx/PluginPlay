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

.. _designv2_path_class:

####
Path
####

A ``Path`` names a parameter or a submodule of a module (collectively a
"variable"), by the names of the submodules that lead to it, followed by
the variable's name, *e.g.*, ``"A/B/Variable"`` (see :ref:`designv2_path`). It
may start at the root of a module graph (``/``) or
at the module it is used on (``./``), and it may contain the wildcard ``**``,
which stands for any number of module names.

*****************
Statement of Need
*****************

The user, plugins, and drivers configure modules they did not write, and which
may be several levels below the module they hold. Overlay rules, changing a
binding, and inspecting a module graph all have to name such a variable (see
:ref:`designv2_overlay`). ``Path`` is the one way to do that, so that the
rules for writing and matching a path are implemented once.

**************
Considerations
**************

The considerations are numbered so that discussions can refer to them.
``Path`` is a new feature, so all of them are marked *(new)*.

PA1. Names lead to the variable *(new)*
   A path is a list of names. With the exception of the last name in the
   path, which names a variable, all other names in the path always name
   submodules. The name of a submodule is set by the calling module, and is
   usually not the name provided by the module's developer.

PA2. Anchors and suffixes *(new)*
   Where the first name is looked up depends on how the path starts:

   - ``/``: at the root of the module graph the path is used on.
   - ``./``: at the module the path is used on, *e.g.*, the module an overlay
     is applied to, or the module a recursive algorithm has reached (see
     PA7). On the root of a module graph, ``/`` and ``./`` are the same.
   - Anything else: anywhere below the module the path is used on, *i.e.*, the
     path matches every full path which ends with it, so
     ``"A/B"`` matches ``"/C/A/B"``. Short paths are easier to write and
     read, and are usually unique.

   ``"/"`` alone names the root module, and ``"."`` alone the module the path
   is used on. Neither names a variable, so they can only be used where a
   module may be named, *e.g.*, to inspect a module graph.

PA3. Wildcard *(new)*
   The name ``**`` matches any number of submodule names, including none, so
   ``"**/A"`` matches every variable named ``"A"``, at any depth. A path may
   have several wildcards. The last name can not be ``**``, since it names the
   variable.

PA4. The empty path *(new)*
   The empty path, ``""``, names nothing and matches nothing. It is what is
   left of a path once its last name has been used, and so is where an
   algorithm which recurses on a path stops (see PA7).

PA5. String form *(new)*
   A path is written as its names joined by ``/``, after its anchor, if any.
   Variable names can not contain ``/``, and can not be ``.`` or ``**`` (see
   V1 of :ref:`designv2_variable`), so no name has to be escaped, and none is
   mistaken for an anchor or a wildcard.

PA6. Ignores case *(new)*
   Names in a path are compared ignoring case, as variables are looked up
   (see BM1 of :ref:`designv2_binding_map`). Two paths are equal if they have
   the same anchor and would match the same variables.

PA7. Matching is separate from modules *(new)*
   ``Path`` does not know about modules. It can say whether it matches a full
   path (*i.e.*, a path with an anchor and without a wildcard) and it can be
   taken apart one name at a time. Listing the full paths of a module's
   variables, following a path through modules, and requiring that a path
   without a wildcard match exactly one variable (see :ref:`designv2_path`) are
   left to the classes that hold the modules. ``Path`` can not check the latter,
   since whether a path is unique depends on the modules. Keeping modules out
   of ``Path`` also lets it be designed before them.

PA8. Checked when made *(new)*
   An empty name, a name ``.`` after the start, a path ending in ``**``, or a
   name which is not valid for a variable is an error when the path is made,
   so it is reported where the path was written. Repeated wildcards, *e.g.*,
   ``"a/**/**/b"``, are reduced to one.

PA9. Python parity *(new)*
   Python can make, print, compare, match, and take apart paths, and wherever
   PluginPlay takes a path, it also accepts a ``str`` or a list of names.

Not required
============

- **Naming inputs and results.** Fields are bound by the caller and the
  module, at each call (see :ref:`designv2_variables_and_bindings`), so no
  configuration names them.
- **Naming a place.** All paths that reach a module bound in several places
  name the same variables of that module (see :ref:`designv2_path`). Which
  modules are shared is decided by the module graph.
- **Going up.** There is no ``..``, since a path is used on a module to name
  what is below it. A driver sees only its subtree (see
  :ref:`designv2_driver`).
- **Other wildcards.** Neither a wildcard for exactly one name, nor patterns
  within a name, *e.g.*, ``"Submo*"``, are needed by the use cases so far
  (`YAGNI`_).
- **Every variable below a module.** A path ends with the name of one
  variable. Seeing every variable below a submodule is a matter of inspecting
  the module graph at that submodule's path.

****************
Existing Options
****************

- ``std::filesystem::path`` splits on ``/`` and has ``.``, but the rest of
  its meaning, *e.g.*, ``..`` and root names, comes from file systems, and it
  compares names exactly (PA6). It has no wildcard (PA3).
- Glob libraries and ``fnmatch`` match characters, not names, so ``*`` would
  also match ``/``.
- JSON Pointer (RFC 6901) names values in a document with ``/``, but has no
  wildcard, and has to escape ``/`` in names.
- ``**`` is borrowed from the shell's ``globstar`` and from ``.gitignore``
  files, where it also matches any number of directories, including none.

******
Design
******

.. code-block:: c++

   enum class PathAnchor { none, root, current };

   template<>
   struct ClassTraits<Path> : CommonTypes {
       using name_list   = std::vector<string_type>;
       using anchor_type = PathAnchor;
   };

   class Path {
   private:
       using traits_type = ClassTraits<Path>;

   public:
       using string_type = typename traits_type::string_type;
       using name_list   = typename traits_type::name_list;
       using anchor_type = typename traits_type::anchor_type;

       Path() = default;                                        // "" (PA4)
       Path(const string_type& path);                           // PA5, PA8
       Path(const char* path);
       Path(name_list names, anchor_type anchor = anchor_type::none);
       Path(std::initializer_list<string_type> names);

       const name_list& names() const noexcept;                 // PA1
       anchor_type anchor() const noexcept;                     // PA2
       bool empty() const noexcept;                             // PA4
       bool has_wildcard() const noexcept;                      // PA3

       bool matches(const Path& full) const;                    // PA7
       const string_type& front() const;                        // PA7
       Path tail() const;                                       // PA7

       string_type to_string() const;                           // PA5

       bool operator==(const Path& rhs) const noexcept;         // PA6
       bool operator!=(const Path& rhs) const noexcept;

   private:
       name_list m_names_;
       anchor_type m_anchor_ = anchor_type::none;
   };

   std::ostream& operator<<(std::ostream& os, const Path& path);

``Path`` is a small value class. A path is made from its string form, or from
its names and an anchor, which is ``none`` unless given. The constructors are
not ``explicit``, so that a string can be passed wherever a path is expected,
and they throw ``std::invalid_argument`` for the paths PA8 rejects. ``empty``
is true only for ``""``. ``"/"`` and ``"."`` have no names, but are not
empty.

Matching
========

``matches`` takes a full path and throws if it has no anchor or has a
wildcard. A path anchored at ``/`` only matches full paths anchored at ``/``,
and likewise for ``./``, and it must match all of their names. A path without
an anchor matches a suffix of the names of either kind. A ``**`` matches any
number of names. The empty path matches nothing. Paths have a few names, so
``matches`` simply tries each way of matching the wildcards.

.. code-block:: c++

   Path full("/A/B/C");

   Path("**/C").matches(full);    // true
   Path("**/C").matches("/C");    // true, ** is empty
   Path("B/C").matches(full);     // true, a suffix
   Path("B/C").matches(full);     // true, PA6
   Path("/B/C").matches(full);    // false, anchored
   Path("/A/**/C").matches(full); // true
   Path("./A/C").matches(full);   // false, ./ not /
   Path("").matches(full);        // false, PA4

   Path("A/**");   // throws, the last name must be a variable's (PA8)

Note that ``"D"`` and ``"**/D"`` match the same variables, but
are used differently: the first must match exactly one, and the second may
match any number (see :ref:`designv2_path`).

Following a Path
================

``front`` is the first name, and ``tail`` is the path without it. Once the
first name is found, the rest must start at the module reached, so ``tail`` is
anchored at ``./``, *e.g.*, the tail of ``"/A/B"`` is
``"./B"``. The tail of a path with one name is ``""``. Both throw if
the path has no names. A class which holds modules can then follow a path
recursively, *e.g.*, to find the variables a path names below module ``M``:

.. code-block:: text

   find path p, used on module M -> variables
      if p is ""                         : return nothing      (PA4)
      if p has no anchor                 : return find "./**/" + p, used on M
      if p has no names, i.e., "/" or "." : return nothing     (a module)
      if p's front is "**"
         return find p's tail, used on M,
                and find p, used on each module bound to a submodule of M
      v = the variable of M named p's front, or return nothing
      if p's tail is ""                  : return v
      return find p's tail, used on the module bound to v      (v a submodule)

A path anchored at ``/`` is first moved to the root by the caller. A real
implementation also has to report each variable once, even if it is reached
in more than one way.

Python
======

.. code-block:: python

   import pluginplay as pp

   p = pp.Path("**/C")
   p.matches("/A/B/C")  # True
   p.names()                                       # ["**", "C"]
   p.anchor()                                      # pp.PathAnchor.none
   p.front()                                       # "**"
   p.tail()                                        # "./C"
   str(p)                                          # "**/C"
   p == pp.Path("**/C")              # True

A ``str`` or a list of names is implicitly converted to a ``pp.Path``.

.. _YAGNI: https://nwchemex.github.io/author/principles/yagni/
