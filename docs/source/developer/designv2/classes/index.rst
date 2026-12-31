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

.. _designv2_classes:

#######
Classes
#######

These pages design the classes which implement the pieces of
:ref:`designv2_concepts`, one class per page. The pages are grouped by layer
(see :ref:`designv2_layers`), from the bottom layer up, and are written in an
order in which each class depends only on the classes before it.

***********
Conventions
***********

Every class page follows these conventions.

- **The interface is kept, not the classes.** Where PluginPlay's first design
  already has an interface for something, *e.g.*, ``any_cast``, the second
  design keeps it, unless the page says why it changes. The classes behind
  the interface may be new.
- **The second design is implemented beside the first.** Both are built at
  the same time, so that the second design can be rolled out in parts. The first
  design should be considered deprecated, and the second design should be used
  for new code.
- **Member types have one source of truth.** PluginPlay follows the
  `traits class idiom`_. Every public class ``T`` has a specialization of
  ``pluginplay::ClassTraits<T>``, and its member types are aliases of that
  specialization's types. Types shared across PluginPlay, *e.g.*, the string
  and size types, are defined once in ``pluginplay::CommonTypes``, which the
  specializations derive from. The aliases in ``pluginplay::type`` which the
  second design keeps are aliases of traits types.
- **No PIMPL without a reason.** A class uses the `PIMPL idiom`_ only if the
  page names which of the reasons on that page applies to it. Otherwise its
  data members are ordinary private members. PIMPL added because a class
  might need it later is not carried over from the first design (`YAGNI`_).
- **Python is designed with the class.** Everything a user can do with a
  class from C++ can be done from Python, with the same meaning, so each page
  includes the class's Python interface.

Each page follows the outline in `Writing Design Documentation`_: what the
class is, why it is needed, the considerations it must satisfy, existing
options, the design, and what is left out.

.. toctree::
   :maxdepth: 1
   :caption: Values:

   values/type_info
   values/any_value

.. toctree::
   :maxdepth: 1
   :caption: Property Types:

   property_types/variable
   property_types/field
   property_types/binding
   property_types/binding_map
   property_types/property_type_info
   property_types/property_type

.. toctree::
   :maxdepth: 1
   :caption: Modules:

   modules/parameter
   modules/submodule
   modules/module_implementation
   modules/module
   modules/module_of
   modules/constant_module

.. toctree::
   :maxdepth: 1
   :caption: Configuration:

   configuration/path
   configuration/overlay

.. _traits class idiom: https://nwchemex.github.io/author/idioms/traits_class/
.. _PIMPL idiom: https://nwchemex.github.io/author/idioms/pimpl/
.. _YAGNI: https://nwchemex.github.io/author/principles/yagni/
.. _Writing Design Documentation: https://nwchemex.github.io/author/documenting/writing_design_documentation/
