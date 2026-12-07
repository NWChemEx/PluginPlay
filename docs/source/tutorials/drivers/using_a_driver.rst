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


.. _using_a_driver:

**************
Using a Driver
**************

This page uses the ``ForceDriver`` written in :ref:`writing_a_driver`. It
computes the force on a particle with charge 1 at the origin, from a charge of
1 at :math:`x=1` and a charge of 2 at :math:`x=2`.

Adding the Driver
=================

A driver is added to the ``ModuleManager`` like any other module, and its
submodules are set with ``change_submod``. Here the modules the driver
configures come from the ``pluginplay_examples`` plugin (in Python, from a
plugin of Python versions of the same modules):

.. tabs::

   .. tab:: C++

      .. literalinclude:: ../../../../tests/cxx/doc_snippets/test_drivers.cpp
         :language: c++
         :lines: 33-36
         :dedent: 4

   .. tab:: Python

      .. literalinclude:: ../../../../tests/python/doc_snippets/test_drivers.py
         :language: python
         :lines: 60-63
         :dedent: 8

Running the Driver
==================

A driver is run like any other module. With its default settings,
``ForceDriver`` uses the unscreened electric field, and the force is
:math:`(5.5, 0, 0)`:

.. tabs::

   .. tab:: C++

      .. literalinclude:: ../../../../tests/cxx/doc_snippets/test_drivers.cpp
         :language: c++
         :lines: 38-39
         :dedent: 4

   .. tab:: Python

      .. literalinclude:: ../../../../tests/python/doc_snippets/test_drivers.py
         :language: python
         :lines: 65-66
         :dedent: 8

Running a module resolves it into a call graph (see
:ref:`call_graph_class_design`), and the driver's settings are applied to the
modules below it in that call graph only. The ``ModuleManager``'s modules are
not changed, so other modules that use "Classical Force", for example, still
get the unscreened electric field. Nothing is locked, so the driver can be
changed and run again.

Changing the Settings
=====================

The driver's settings are its inputs and submodules, so they are changed with
``change_input`` and ``change_submod``. To keep the driver's defaults around,
copy it first. With screening on and a threshold of 1.5, only the charge at
:math:`x=1` contributes to the electric field, and the force is
:math:`(5, 0, 0)`:

.. tabs::

   .. tab:: C++

      .. literalinclude:: ../../../../tests/cxx/doc_snippets/test_drivers.cpp
         :language: c++
         :lines: 43-48
         :dedent: 4

   .. tab:: Python

      .. literalinclude:: ../../../../tests/python/doc_snippets/test_drivers.py
         :language: python
         :lines: 70-74
         :dedent: 8

Configuring a Call Graph
========================

Settings can also be made for one calculation, without changing any module.
``ModuleManager::resolve`` returns the call graph of the driver, whose
settings are the inputs of the driver and of every module below it. A setting
is named by its key, or, if several modules have an input with that key, by
the keys of the submodules on the way to it, *e.g.*,
``"electric field/threshold"``. Running the call graph locks it:

.. tabs::

   .. tab:: C++

      .. literalinclude:: ../../../../tests/cxx/doc_snippets/test_drivers.cpp
         :language: c++
         :lines: 61-65
         :dedent: 4

   .. tab:: Python

      .. literalinclude:: ../../../../tests/python/doc_snippets/test_drivers.py
         :language: python
         :lines: 83-87
         :dedent: 8

"threshold" names the driver's input. "Coulomb's Law with screening" has a
"threshold" too, but the driver sets it, so a bare name matches the driver's.
Changing "screen" switches the driver's branch at once, so the screened
module's settings can be named right after it.

Settings With No Effect
=======================

A setting has no effect if the module it targets is not called by the driver,
if another setting overrides it, or if it belongs to a branch of the driver
that is not taken. ``ForceDriver`` passes "threshold" on only when "screen" is
true. If the user changes "threshold" but leaves "screen" false, the change
does nothing. Such settings are *inactive*. The call graph's
``inactive_settings()`` lists them, and they are logged as warnings when the
call graph is locked:

.. tabs::

   .. tab:: C++

      .. literalinclude:: ../../../../tests/cxx/doc_snippets/test_drivers.cpp
         :language: c++
         :lines: 70-74
         :dedent: 4

   .. tab:: Python

      .. literalinclude:: ../../../../tests/python/doc_snippets/test_drivers.py
         :language: python
         :lines: 92-96
         :dedent: 8

With its default settings, ``ForceDriver`` reports nothing: "threshold" was
not changed, so nothing the user asked for was ignored.

Overriding the Driver's Choices
===============================

Most choices a driver makes are its inputs and submodules, and are changed as
above. For the rest, the user sets the input or submodule of the module below
the driver directly. The user's settings win over the driver's: a submodule
is bound with the ``ModuleManager``'s ``change_submod``, and an input is set on
the ``ModuleManager``'s module or on the call graph. The driver's setting that
was overridden is listed by ``inactive_settings()``. If the driver marked the
setting as required, resolving the call graph throws instead.

Here the user picks the screened electric field without turning on "screen".
Since the "screen" branch is not taken, the driver does not pass its
"threshold" on, so the user also sets the screened module's threshold:

.. tabs::

   .. tab:: C++

      .. literalinclude:: ../../../../tests/cxx/doc_snippets/test_drivers.cpp
         :language: c++
         :lines: 80-85
         :dedent: 4

   .. tab:: Python

      .. literalinclude:: ../../../../tests/python/doc_snippets/test_drivers.py
         :language: python
         :lines: 106-112
         :dedent: 8
