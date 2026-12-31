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

.. _designv2_run_trace:

#########
Run Trace
#########

.. note::

   This is a proposal. It is not part of the second design, which does not
   record what a module graph did when it ran.

.. note::

   This proposal is largely still in the form in which it was first generated.
   If it is picked back up, it will likely need to be resynched with the state
   of the second design.

A run trace records what a module graph actually did when it ran. This
includes:

- which submodules were called and by which module,
- whether a driver had rewired the binding,
- whether the call failed, and
- the result bindings of the calls the user selects.

The ``RunTrace`` class holds these records. It is an artifact of running a
module graph, so it would be in the session layer (see
:ref:`designv2_layers`), and uses the module graph to name where each call was
made.

The run trace records only what happened during the calls. What the module
graph knows before the run, *e.g.*, which configuration bindings are
inactive, stays in the module graph (see :ref:`designv2_module_graph`).

This proposal was written when a module's code was given the module's own
submodule bindings, and called a submodule through its ``Binding``. It is now
given a copy of the bindings, made for each run (see MI13 of
:ref:`designv2_module_implementation_class`), and calls the ``Module``
directly. The address of a binding no longer identifies an edge, so the
proposal would have to be adapted.

Nothing in the second design depends on this proposal. Adopting it adds:

- a call observer to the modules layer, and a check for one in
  ``Binding<Submodule>::run_as`` (see `Recording a Call`_);
- the rule that a driver runs a rewired submodule through the original
  binding (RT3); and
- ``RunTrace`` to the session layer (see `Recording the Calls`_).

*****************
Statement of Need
*****************

A module graph shows the configuration of a calculation before it runs. In
general a configured module graph has many possible execution paths. However,
only one path will actually be taken at run time. This is because drivers make
decisions from run time data (see :ref:`designv2_driver`), and constant modules
can reuse some run time data, thus bypassing some submodule calls (see
:ref:`designv2_constant_module`). When running a module graph leads to a
surprising result, the user needs to see what ran, and where, without adding
print statements to modules they did not write. Similarly, the user may want to
store a record of the calls for provenance or later analysis. A run trace
provides the record of how the module graph actually ran.

**************
Considerations
**************

The considerations are numbered so that discussions can refer to them. The
first design has no run trace, so all of them are marked *(new)*.

RT1. An artifact of a module graph *(new)*
   A run trace is made by running a module graph, and names where each call
   was made by the module graph's paths (see :ref:`designv2_path_class`).
   Running a module without a module graph records nothing.

RT2. Calls through bindings *(new)*
   With the exception of the root module, which has no binding, all modules are
   called through a submodule binding (see :ref:`designv2_binding`). Recorded
   calls are stored as bindings. The binding identifies the edge exactly, even
   when one module is bound to several submodules of the same caller. Rewiring
   a submodule or using another configuration results in a different binding,
   and thus a different edge. A submodule which is called several times,
   *e.g.*, once per iteration, is recorded once per call, in the order the
   calls began.

RT3. Run-time rewiring *(new)*
   A call through a binding which a driver rewired while it ran (see
   :ref:`designv2_driver`) records the module which ran and the module the
   binding holds, so that the user can see what the driver changed.

RT4. Constant modules *(new)*
   Whether a constant module answered a call or passed it on is visible
   without special support: a call it passes on is a call through its own
   submodule binding, to the module it replaces.

RT5. Results of selected calls *(new)*
   The user selects the calls whose result bindings are recorded, *e.g.*, by
   path, as they name bindings. Usually only some intermediates are wanted,
   so a selection is a subset of the calls: none, which is the default, some,
   or all. Recorded results share their values with the results the caller
   got (see B5 of :ref:`designv2_binding`), so recording copies no values,
   but it keeps the selected values alive as long as the trace.

RT6. Failures *(new)*
   A call which throws is recorded with the error's message, and the
   exception continues to propagate. The calls recorded before the error stay
   in the trace, which is when the trace is most useful.

RT7. Free when not tracing *(new)*
   The modules layer knows nothing about run traces. It offers one hook,
   which the session layer uses to record calls. When nothing is traced, a
   call costs only a check that no one is observing.

RT8. Any thread *(new)*
   A module may call its submodules from threads it starts. The record of a
   call depends only on the binding and the module, not on which thread made
   the call, so such calls are recorded like any other.

RT9. Records, not configuration *(new)*
   A run trace can not change, or be used to change, anything about the
   calculation, and does not copy what the module graph knows.

RT10. Python parity *(new)*
   Python can run a module graph with a trace, select results, and read and
   print the records. A module written in Python calls its submodules in the
   same way, and its calls are recorded in the same way.

Not required
============

- **Which call of the caller made a call.** A trace records that the caller
  module called a submodule through a binding, not which of the caller's own
  calls, *e.g.*, which step of an optimizer, made it. Nothing needs it so far
  (`YAGNI`_), and not tracking it is what makes calls from any thread free of
  special handling (RT8).
- **Inputs.** Recording the input bindings of a call would deep copy every
  input which refers to the caller's object (see B6 of
  :ref:`designv2_binding`).
- **Timing.** Profiling is a different need.
- **Reading a trace while it is recorded.** A trace is read after the run
  returns or throws.
- **Other runs during a traced run.** While a run is traced, nothing else in
  the process may run modules, traced or not. There is one observer per
  process (see `Recording a Call`_), and module graphs may share modules, so
  the calls of another run could be recorded as if the traced run made them.
  A second traced run throws; an untraced run is not detected.
- **Which bindings were never used.** Answered by the module graph from a
  trace.
- **Serialization.** As for ``AnyValue``.

****************
Existing Options
****************

- The first design's ``Recorder`` is a module which records the results of
  the module it wraps. It records only where the user puts it, only results,
  and not the calls below it.
- The first design's ``CallGraph`` is the resolved configuration, not what
  ran.
- Logging, *e.g.*, ParallelZone's logger, records text, which can not be
  walked or matched to places.
- Distributed tracing, *e.g.*, OpenTelemetry, records a tree of timed spans
  by passing the current span along with each operation. A run trace needs
  less: the edge of each call, which the binding already identifies, so
  nothing has to be passed along.

******
Design
******

The design has two parts: a hook in the modules layer, which reports each
call made through a submodule binding, and ``RunTrace`` in the session layer,
which records what the hook reports and names it with the module graph.

Recording a Call
================

A module's code calls its submodules through the bindings it is given, as in
the first design: ``submods.at("Fock builder").run_as<PT>(args...)``. Here
``submods`` is the module's own ``BindingMap<Submodule>``, and ``at`` returns
the ``Binding<Submodule>``, whose ``run_as`` calls the module bound to it (see
:ref:`designv2_binding` and :ref:`designv2_submodule`). The map is given by
reference, so the address of a binding identifies its edge as long as the
module holding it lives. Before and after the call, ``run_as`` reports to a
call observer, if there is one:

.. code-block:: c++

   namespace detail_ {

   class CallObserver {
   public:
       using token_type       = std::size_t;
       using binding_type     = Binding<Submodule>;
       using const_module_ptr = std::shared_ptr<const Module>;
       using result_map       = BindingMap<Field>;

       virtual ~CallObserver() noexcept = default;

       // Before the call; module is what runs, which a rewire may change
       virtual token_type begin(const binding_type& through,
                                const_module_ptr module) = 0;
       // After the call returns, with its result bindings
       virtual void end(token_type call, const result_map& results) = 0;
       // When the call throws, before the exception propagates
       virtual void fail(token_type call, const std::string& what) = 0;
   };

   // The observer of this process, or null
   CallObserver* call_observer() noexcept;
   void set_call_observer(CallObserver* observer) noexcept;

   } // namespace detail_

``CallObserver`` is in the modules layer, and knows nothing about run traces
(RT7). There is one observer per process, rather than one per thread, so a
call from any thread is reported (RT8). The module is passed as a
``std::shared_ptr``, so that the observer can keep a module made at run time
alive. If there is no observer, ``run_as`` calls the module after one check
of a pointer. Otherwise it calls ``begin``, calls the module, and calls
``end`` with the result bindings before they are unwrapped, or ``fail`` and
rethrows. The observer must be safe to call from several threads at once.

A driver which rewires a submodule while it runs (see
:ref:`designv2_driver`) runs the new module through the original binding, so
the observer gets the binding of the edge and the module which actually ran
(RT3). How the driver does so is not designed here. A constant module calls
the module it replaces through its own submodule binding, so a call it passes
on is reported like any other (RT4).

Recording the Calls
===================

.. code-block:: c++

   template<>
   struct ClassTraits<RunTrace> : CommonTypes {
       using module_type      = Module;
       using const_module_ptr = std::shared_ptr<const Module>;
       using result_map       = BindingMap<Field>;
       using path_list        = std::vector<Path>;
   };

   class RunTrace {
   public:
       class Call;
       using selector_type = std::function<bool(const Call&)>;

   private:
       using traits_type = ClassTraits<RunTrace>;

   public:
       using string_type = typename traits_type::string_type;
       using module_type = typename traits_type::module_type;
       using result_map  = typename traits_type::result_map;
       using path_list   = typename traits_type::path_list;

       explicit RunTrace(selector_type select = {});         // RT5

       static selector_type all();                           // RT5
       static selector_type at(path_list paths);             // RT5

       template<typename PT, typename... Args>
       auto run_as(const ModuleGraph& graph, Args&&... args); // RT1

       const std::vector<Call>& calls() const noexcept;      // RT2

       std::ostream& print(std::ostream& os) const;

   private:
       selector_type m_select_;                              // empty: none
       std::vector<Call> m_calls_;                           // RT2
       // which module holds each binding, for paths(); see below
   };

   class RunTrace::Call {
   public:
       const module_type* caller() const noexcept;           // null: root
       const string_type& name() const noexcept;             // RT2
       path_list paths() const;                              // RT1

       const module_type& module() const noexcept;           // RT2
       const module_type* replaced() const noexcept;         // RT3

       const result_map* results() const noexcept;           // RT5
       const string_type* error() const noexcept;            // RT6
   };

   std::ostream& operator<<(std::ostream& os, const RunTrace& trace);

``run_as`` runs the root module of ``graph`` as ``PT``, with ``RunTrace`` as
the call observer, and returns what the module returns. It records the root
call itself, since no binding leads to it. It throws if another run is being
traced (see `Not required`_), or if the trace is not empty. ``calls`` holds
every call, in the order they began. ``Call`` has no public constructor, so a
trace is read-only for everyone but ``run_as`` (RT9). ``replaced``,
``results``, and ``error`` return null when there is nothing to return.

To name the caller of a call, the trace needs to know which module holds the
binding it went through. Before the run, it notes, for each module of the
graph, the addresses of its submodule bindings. When a module it has not
seen runs, *e.g.*, one a driver made by rewiring, it notes that module's
bindings too, and keeps the module alive, so that the addresses stay valid.
Every call goes through a binding of a module which has already run, so its
caller is always known. ``paths`` gives the paths of the binding: those of
the caller in the module graph, or, for a module made at run time, those of
the binding it ran through, followed by the binding's name. A module bound in
several places is reached by several paths (see :ref:`designv2_path`).

``selector_type`` is the one member type which is not an alias of
``ClassTraits<RunTrace>``, since it names the nested ``Call``, which the
traits can not name before ``RunTrace`` is defined. A selector is evaluated
when a call returns. An empty selector selects no call, ``all`` selects every
call, and ``at`` selects the calls one of whose paths matches one of
``paths`` (see :ref:`designv2_path_class`):

.. code-block:: c++

   // The results of every call of "f", wherever it is
   RunTrace trace(RunTrace::at({"**/f"}));

Printing
========

``print`` writes the calls as a tree of edges: each line is a binding, with
the module which ran through it and the number of calls, if more than one,
and under it the bindings of that module which were called. For the
walkthrough of the crude, then accurate, optimization (see
:ref:`designv2_operations`), with module names made up for the example:

.. code-block:: text

   Optimizer
     g: Iterate
       Guess: Initial guess
       f: Method B (12 calls)
     g: Iterate [rewired]
       Guess: Constant module
       f: Correction (4 calls)
         f: Method B (4 calls)

The second line for ``"g"`` is the rewired module, which is another edge. Its
``"Guess"`` is the constant module the driver bound, which answered every
call, since no call went through its own binding, and its ``"f"`` is wrapped
by ``"Correction"``. A binding whose call threw ends with ``[threw: ...]``
and the error's message.

Python
======

.. code-block:: python

   import pluginplay as pp

   trace = pp.RunTrace(pp.RunTrace.at(["**/f"]))   # some results
   energy = trace.run_as(TotalEnergy(), graph, molecule)

   for call in trace.calls():
       print(call.name(), call.paths(), call.error())
       if call.results() is not None:
           ...

   print(trace)                                    # the same text as in C++

``pp.RunTrace.Call`` is read-only. A selector may also be a Python callable
taking a ``Call``. In a module written in Python, ``submods.at(name)``
returns the ``pp.SubmoduleBinding``, whose ``run_as`` reports the call in the
same way (RT10). ``results`` returns a ``pp.FieldBindingMap``, and ``paths``
a ``list`` of ``pp.Path``.

**********************
Further Considerations
**********************

- **Size.** A trace of an iterative calculation grows with the number of
  iterations, and keeps the selected results alive. If the calls themselves
  become a problem, a trace could keep only a count for each edge, plus the
  calls whose results are selected.
- **Selecting fields.** A selected call keeps all of its result bindings.
  If only some fields of large results are wanted, the selector could also
  return which fields to keep.
- **Which call of the caller.** If it is needed, *e.g.*, to tell the
  optimizer steps apart, the hook can pass the caller's call along, which
  costs passing it to threads the module starts (see `Not required`_).
- **Other runs during a traced run.** If needed, ``run_as`` can run private
  copies of the graph's modules, which share the values of their bindings.
  Every binding address would then belong to one run, and the trace could
  ignore calls through bindings it does not know.

.. _YAGNI: https://nwchemex.github.io/author/principles/yagni/
