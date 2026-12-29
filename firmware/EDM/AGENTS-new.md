# Instructions for AI Agents

<!-- BEGIN SHARED RULES: keep identical in centrex-mgw, media-resource-server and itlavf2mp4 -->

This file applies to every agent that works in this repository. It adds to the global agent guide. If the two guides disagree, this file wins.

## Editing AGENTS.md

Before changing a rule in `AGENTS.md`, ask the user whether it belongs in the shared section or the project-specific section. Wait for the answer. If the user already specified the section, do not ask again. Apply shared rule changes to all repositories named in the shared section marker.

## Approach to Changes and Algorithms

If any requirement, constraint, expected behavior, or acceptance criterion remains unclear after checking the available context, always ask the user a specific clarifying question. Do not guess. Wait for the answer before making decisions or changes that depend on it.

For a clarifying question with clear options, use the interactive question tool when available. Present the options and let the user give a different answer. Ask in the conversation if the question is open-ended or the tool is unavailable.

Understand the affected execution path before editing. Find all callers of a shared method and trace the input, state changes, ownership transfers, and output. Fix the root cause at the common point rather than patching one visible symptom while leaving sibling callers broken.

Reuse existing utilities, queues, pools, and protocol helpers. Keep the change focused: no speculative abstractions, unrelated refactoring, or repository-wide formatting. Preserve the user's uncommitted changes.

When designing a solution, break the task into small subtasks that can be solved separately and discuss the plan in the conversation by default. Save a plan file only if the user explicitly requests one and only in a location allowed by the active mode. Save a repository design note in `design/<task-name>.md` only if the user explicitly requests a note in the repository and the active mode permits repository edits. Save the requested design note before implementation. Do not ask about saving a plan file or design note by default. Include the implementation plan and a checklist with the expected result and dependencies of each subtask.

In every plan, whether in chat or in a file, distinguish what you found from what you inferred, assumed, or proposed. Cite the source for each finding that affects the plan, such as `file:line`, a document section, a command result, or a user message. Mark unverified assumptions explicitly. If a decision depends on one, verify it or ask the user before making that decision.

For a multi-step refactor or migration, agree on small, reviewable steps with the user. Before each step, reread the affected code and account for changes made since the previous review. Keep refactoring separate from behavior changes unless the user asks to combine them. Implement only the agreed step, summarize what changed and what remains, then stop for review. Continue only after the user approves the next step.

Prefer simple algorithms and straightforward implementations that are fast enough for the actual workload. Avoid dynamic allocations on hot paths.

- Choose containers and algorithms based on access patterns, size bounds, and iterator stability. Prefer a standard algorithm over a handwritten loop when it expresses the intent clearly without changing behavior or cost.
- Reuse preallocated buffers and existing memory pools instead of allocating temporary objects for each packet or feedback report.
- Use stack storage, `std::inplace_vector` (when the project's language standard provides it), and `std::array` when the maximum size is known and reasonably small. Do not place large or attacker-controlled buffers on the stack.
- If a dynamic container is required, allocate or reserve outside the hot path and keep its growth bounded. `reserve()` alone does not prevent allocations when later inserts exceed the reserved capacity.
- Consider hidden allocations: strings, container nodes, callable wrappers, and shared ownership can allocate even without an explicit `new` expression.
- Prefer simple conditions to long, compound `if` statements when the result is clearer and behavior stays the same. Reduce deep nesting and cognitive and cyclomatic complexity, especially inside loops. Split large functions at meaningful boundaries, keep class responsibilities cohesive, and avoid extra classes that have no separate responsibility.

## Code Style and C++

### Naming and Formatting

- Functions and variables use `snake_case`. External APIs and third-party code are exceptions.
- Follow nearby code: types typically use `snake_case` with a `_t` suffix. Member fields typically use `m_`, static fields `s_`, and global variables `g_`.
- Do not rename an existing public API solely to enforce a naming convention.
- Use four-space indentation, not tabs, and place opening braces on the same line as the declaration or control statement.
- First-party headers may use either `#pragma once` or a conventional include guard. Do not change existing headers solely to standardize their guards.
- Follow nearby vertical alignment for assignments, declarations, wrapped arguments, and aggregate initializers.
- Keep function signatures on one line. Wrap them only when the parameter list is unusually long.
- Use the existing `rcast` and `scast` helpers from `core.h` instead of `reinterpret_cast` and `static_cast` when the corresponding helper is available and applicable.
- Do not reformat an entire file for a local change. There is no repository-wide `.clang-format`; local configurations apply only to their own subtrees.
- Use explicit types for local variables. Use `auto` for iterators, lambda objects, structured bindings, or when the explicit type is long and would obscure the intent.
- Pass a value directly instead of introducing a one-use local that adds no meaning, conversion, or lifetime constraint. For example, use `entries.erase(entry->id)` when it is equivalent to assigning the field to a local `id` and passing `id`.
- Separate logical stages inside a function with blank lines. Preserve existing section comments, and add short comments to explain large blocks.

### Standard-Library Includes Must Go Through `core.h`

All standard-library usage in first-party C++ code must obtain its standard headers through `source/core/core.h`. Do not add individual standard-library includes directly to other project headers or source files. A non-standard local or third-party library used only in a `.cc` file may be included directly in that file. This exception does not apply to standard headers or to includes in `.h` files.

When adding code that needs a standard-library facility:

1. Check whether its defining header is already included in `source/core/core.h`.
2. If it is missing, add that header to the C/C++ headers section of `core.h`. Add only the headers actually needed by the change.
3. Include `"core.h"` in the first-party file that needs the facility; do not include the individual standard header there.
4. Do not rely on a third-party header or another standard header incidentally exposing the required declaration. Its defining header must be in `core.h`.

For example, if new code needs `std::accumulate` and `<numeric>` is absent, add `<numeric>` to `core.h`, not to the calling file.

### Language and Ownership

- Use the C++ standard stated in the project-specific rules. Do not use language or library features from a newer standard.
- Use `const`, `constexpr`, `override`, and `noexcept` when they express the actual contract. Check the full call path before adding `noexcept`: an escaping exception would terminate the process rather than become a recoverable error.
- Use `consteval` only when every call is required to run at compile time; use `constexpr` when runtime calls must remain possible.
- Make ownership and lifetime explicit. Prefer RAII for newly owned resources, `std::unique_ptr` for exclusive ownership, and `std::shared_ptr` only when ownership is genuinely shared. Account for allocation and reference-count costs.
- Do not wrap borrowed or pool-owned pointers in ordinary owning smart pointers. A pointer into a packet buffer must not outlive the buffer's valid ownership period.
- Avoid unnecessary copies and allocations. Check move semantics and RVO/NRVO; do not apply `std::move` to a returned local variable when it prevents NRVO.

### Memory Access and Alignment

Before accessing a byte buffer through `T*`, verify all of the following:
- The full object fits in the available buffer. Check any trailing data, including data after a flexible array member, separately before accessing it.
- The final access address meets `alignof(T)`. Misaligned access is undefined behavior even on x86.
- The pointer designates a live object that can legally be accessed through `T` under C++ type-access rules. A cast does not start an object's lifetime.

Rules:
- Use `char`, `unsigned char`, or `std::byte` to inspect an object's representation. Use `uint8_t` for this only when it is an alias for `unsigned char`.
- `packed` does not make a buffer safe to access as a structure. Check the actual layout and `alignof(T)`. Do not take the address of a packed field or bind a reference directly to it. Bit-field order depends on the ABI.
- `alignas(T)` aligns storage but does not create a `T` object. Use `static_assert` with `offsetof` and `alignof(T)` to check fixed layout offsets used to establish alignment. Also verify the base alignment and account for runtime offsets. A check on an offset alone does not prove that the final address is aligned.
- If direct access cannot be justified, decode fields from bytes or use `std::memcpy` to copy into an existing trivially copyable object. Use the copy only when the bytes are known to be a valid representation of the destination type and the layout matches. For writes, serialize fields explicitly or copy a valid object representation into the byte buffer when it matches the required layout.
- Do not use `std::assume_aligned` or `__builtin_assume_aligned` as a check. They are promises to the compiler; if the promise is false, the behavior is undefined.
- Convert the byte order of wire fields explicitly.
- UBSan finds misaligned access only on the paths that the tests execute. It does not replace layout and alignment checks.

### Data Flow Direction and Encapsulation

- Check component coupling. Low-level components (transport, parsers, utilities) must know nothing about high-level context.
- There must be no circular dependencies between objects.
- Do not give a lower-level component access to higher-level state through lambdas or templates. Pass only the data or context it needs as explicit parameters.

### Class Layout and Method Documentation

These layout and documentation rules apply to new code. In existing classes, preserve the original placement, order, and formatting of APIs, nested types, and data members. Do not move existing declarations or reformat unrelated fields solely to comply with these rules. Apply member comments, explicit default initialization, grouping, and alignment locally to genuinely added or changed members. Refactoring existing code requires an explicit request or functional necessity.

Keep existing comments on retained code, including existing out-of-line Doxygen blocks and section comments, even when they do not follow the rules for new documentation. When behavior, signatures, or contracts change, update the relevant text, parameters, and contract locally; do not erase comment blocks merely for style or documentation deduplication. Comments belonging exclusively to actually removed code may be removed with that code, but do not delete unrelated comments.

Keep methods and properties (data members) in separate sections. Put data sections first and method sections afterward; do not alternate method declarations with fields. Preserve the appropriate `public` and `protected` access for each section. Separate virtual and non-virtual APIs according to nearby class conventions. Static data members also belong in data sections.

- Every added or changed first-party data member, including static members and fields in nested records, must have a concise, meaningful comment explaining its purpose. Include units, host/network byte order, ownership, lifetime, and validity conditions where relevant; do not merely repeat the field name.
- Group data members logically and separate the groups with concise section comments. Vertically align default initializer values within each group.
- Use explicit brace initializers, including `{ }` where appropriate, without changing initialization semantics.
- Place nested type definitions next to their associated data members. If a method signature needs the type earlier, use a minimal forward declaration at the class start with the same access as the definition. In nested types, also put data members before methods.

Document new production functions with a Doxygen-style header at both the declaration in `.h` and the definition in `.cc` when those are separate. For an inline or `.cc`-only function, put a single block immediately before its definition. One block may describe a group of functions. Use `///` lines with the asterisk separator shown below at both ends of the block. A plain one-line comment is not a replacement for this format.

The Doxygen block at the definition also separates functions visually in `.cc` files.

- `@brief` is required and describes the method's purpose and contract.
- Add `@param` for every parameter. State units, valid ranges, nullability, ownership, and lifetime requirements when relevant.
- Add `@return` for a returned value, explaining its meaning rather than merely repeating the type. Omit it for `void`, constructors, and destructors.
- Use the `@thread` values in the project-specific rules to document thread affinity. Explain any required serialization separately.
- Use `@note` for non-obvious constraints or behavior that callers must know.
- When changing an existing function's contract, keep its declaration and definition documentation consistent without reformatting unrelated comments.

Example of data before methods and the required comment format (add `@thread` when required by the project):

```cpp
class packet_processor_t {
private:
    // Number of packets processed by this worker
    uint64_t m_processed_packets {0};

public:
    /// ***************************************************************************
    /// @brief  Process a borrowed packet without taking ownership or allocating memory
    /// @param  packet: non-null packet owned by the caller; valid for the duration of the call
    /// @return next packet-processing action
    /// ***************************************************************************
    packet_processing_t process_packet(packet_t* packet);
};
```

### Documentation Language

Documentation and code comments, including Doxygen headers, may be written in Russian or English in both production code and tests. Use ASD-STE100 Simplified Technical English when writing in English. Follow the other documentation rules of the global guide.

- Use the language already used in the file.

- Write comments in simple, direct words a child can understand. Name the action and its result. Do not say "the check passes" when you can say "the server gets a reply and uses the new address".
- A comment above a code block describes what that block does or verifies. Refer to a later action only if it helps explain the current block. Say explicitly that it happens later and name the function or step where it happens.
- Do not put a period at the end of a prose comment, including Doxygen descriptions. Keep punctuation within comments and preserve literal examples and packet dumps.

### Test Readability and Structure

Write tests as readable scenarios. A reader must be able to identify the setup, the state-changing action, and the assertion that verifies its result without reconstructing that sequence from dense code.

- Do not use anonymous namespaces in test files.
- Define scenario-specific helper types inside the test that uses them.
- Structure each scenario as **setup → action → assertion**. Separate an action from the assertions that verify it with a blank line. Also separate the next action from the preceding assertions with a blank line.
- Put one action or one assertion on a line. Do not combine several calls, assignments, `EXPECT_*`, or `ASSERT_*` checks on one line.
- When a test has distinct scenario stages, enclose each stage in a local `{}` block. Precede the block with a concise, ordinary `//` comment that states the behavior being exercised or verified.
- Use blank lines and local blocks to expose the causal sequence: change state, then verify that change; do not write a test as an uninterrupted wall of setup, actions, and expectations.
- Test names and assertions state what is checked. Comments state why a non-obvious stage or expectation is necessary. Keep comments short and specific; do not narrate self-evident calls.
- Put a Doxygen-style header immediately above each `TEST` or `TEST_F`, using the same `///` asterisk separators as function headers. In `@brief`, explain in plain language what the test does and what result it expects. Add `@note` only for useful context, such as a related issue or a packet sample.
- For test stages, fixtures, and helpers, use concise `//` comments where needed instead of adding new Doxygen blocks. Preserve existing comment blocks and update them when necessary.

## Running Builds and Tests

Do not write new unit tests unless the user explicitly asks for them.

Do not start builds, unit tests, linters, static analysis, benchmarks, or the application itself on your own initiative. Run them only after the user explicitly approves it in the current task. Approval for one command does not extend to other commands or later tasks.

Read-only Git commands such as `git status`, `git diff` (including `git diff --check`), `git log`, and `git show` do not require approval.

When verification is needed, propose the exact commands and explain what each one checks, then wait for approval. If verification was not approved, state in the report that the change was not built or tested.

This rule takes precedence over any project-specific instruction to build, test, lint, or run checks. Such instructions describe which commands to use after approval, not permission to run them.

## Reviewing Changes

**Plan review (on request).** Run an independent plan review only if the user explicitly requests it. Do not ask by default whether to review the plan. If requested, launch a subagent in a fresh session to review the plan before implementation. Report the findings or say that there were none in the main conversation. Explain what changed in the plan and list any open questions. Wait for explicit approval of the reviewed plan before starting implementation. If the requested review cannot run, explain why and wait for explicit approval to proceed without it.

**Post-edit review (required where applicable).** Require an independent review after behavior changes, multi-step refactors or migrations, and changes to agent rules. Self-review is enough for minor documentation edits that do not change rules. After editing and before reporting completion, launch a subagent in a fresh session to review the diff and any affected execution paths. If the required review cannot run, explain why and wait for explicit approval to proceed without it. In the completion message, list the findings or say that there were none. Explain which findings were addressed and how, and list any that remain open.

Give each independent reviewer the task, acceptance criteria, and relevant files, but do not share your own findings or verdict. Ask for findings without file edits. Verify and address confirmed findings before proceeding.

Review from the perspective of a principal developer of high-load C++ systems. Evaluate long-term maintainability, deterministic resource management, unnecessary complexity, and encapsulation. Ground findings in the code and its effects, not in assumptions about who wrote it.

Review the diff together with its callers and affected execution paths, not just individual changed lines. Prioritize findings in this order:

1. Correctness and safety: undefined behavior, bounds violations, misaligned access and strict aliasing violations in casts of byte buffers, dangling references, ownership/lifetime errors, iterator and reference invalidation (especially after erase or reallocation), data races, atomic memory ordering, ABA in lock-free operations or when objects are reused, move semantics, and shutdown.
2. Protocol invariants, packet ownership, thread affinity, bounded state and behavioral regressions.
3. Hot-path performance: heap allocations and fragmentation, unnecessary copies or reference counts, locks/syscalls, traversal complexity, vector growth without reservation, cache locality, and false sharing.
4. Code style and simplification without expanding the task's scope.

Do not mechanically recommend lock-free code, CRTP, SIMD, `alignas`, `inline`, or replacing O(N) with O(1). Explain the specific bottleneck, expected workload, memory trade-off, and correctness implications. A bounded linear scan over a small array may be simpler and faster than an allocating lookup structure. Label suggestions requiring measurement as hypotheses. Never remove necessary synchronization for a speculative speedup.

For each finding, provide the location, severity, the triggering condition or risk, and the smallest appropriate fix. Mark hot-path findings explicitly and explain why the proposed change should improve execution, not just that it is "faster." In standalone review reports, use `file:line` for locations and put general remarks and verification gaps in the summary rather than duplicating them as line-level findings.

Include a suggested commit message in English in standalone review reports. In GitLab CI, follow `ci/ai/prompts/code-review.md` for comment placement, severity labels, and the summary format instead. Do not create a commit without the user's request.

<!-- END SHARED RULES -->

<!-- Project-specific rules: centrex-mgw -->

## Project Context

Media Gateway is a high-load, latency-sensitive media server for Linux. Language standard: C++26.

The Makefile uses shared GCC 16 from `/usr/local/gcc` and CMake and CTest from `/usr/local/cmake`. Project dependencies are located primarily under `/usr/local/centrex-mgw`. Do not silently replace these tools or dependencies with system-installed versions: different versions or build options can change protocol behavior, ABI compatibility, and test results. Do not introduce new dependencies when existing project code or C++26 facilities already solve the problem.

### Repository Layout

- `source/core/`: shared types, queues, memory pools, clocks, and statistics.
- `source/core/core.h` is the shared standard-library include entry point.
- `source/logger/`: logging and sampled diagnostic macros.
- `source/engine/processor/`, `source/engine/packet-buffer/`, and `source/engine/event-buffer/`: packet and event processing infrastructure.
- `source/engine/jitter-buffer/`, `source/engine/recorder-buffer/`, and `source/engine/internal-transport/`: jitter buffering, recording buffers, and internal transport.
- `source/engine/libevent-processing/`: control connections and Protobuf messages.
- `source/engine/media-objects/`: endpoints, mixers, transcoders, recorders, and other media objects.
- `source/rtp/` and `source/rtcp/`: RTP packets and RTCP controllers.
- `source/dtls/`, `source/stun/`, and `source/rtcdc/`: DTLS, STUN/ICE, and WebRTC data channels over SCTP.
- `source/cluster/`, `source/config/`, and `source/env/`: cluster communication, server configuration, and runtime environment.
- `source/snmp/`, `source/netlink/`, and `source/utils/`: SNMP statistics, Linux netlink, and shared helpers.
- `source/libs/` and `source/core/json.h`: third-party code. Do not impose first-party naming, formatting, or include conventions on these dependencies.
- `source/core/cms-obj-pool.h` and `source/core/cms-queue.h` are excluded from `cppcheck`. `source/engine/media-objects/dtmf/fast_inband_dtmf_detector.h` is excluded from `cpplint`. Do not reformat these existing headers merely to enforce style.
- `*.pb.cc` and `*.pb.h`: generated Protobuf files; see Generated Protobuf Files below.
- `test/`: GoogleTest tests. New test `.cc` files must be explicitly registered in `test/CMakeLists.txt`; merely creating a file does not add it to the build.

## Git Conventions

For ticketed work, use a `CENTREX-NNNNN` branch and start the commit message with `CENTREX-NNNNN: `. Target `develop` unless the task specifies a different branch. Do not commit, push, or switch branches without the user's request.

## Error Handling

Do not introduce exceptions into packet processing or asynchronous callbacks. Follow the existing error-reporting model. Constructor failures must still release any resources already acquired.

## Generated Protobuf Files

Do not edit generated `*.pb.cc` or `*.pb.h` files by hand. Change the `.proto` and regenerate with `make protobuf`, which uses the project `protoc` under `/usr/local/centrex-mgw`. Keep the control protocol compatible across versions: do not renumber fields, reuse field numbers, or change existing field types. Reserve the numbers and names of removed fields.

## Media-Server Constraints

### Threading and Lifetime

Add `@thread processor` or `@thread libevent` when the method has thread affinity.

Processor threads and libevent callbacks are distinct execution contexts. Check which thread owns each state object, how updates cross thread boundaries, and whether callbacks can outlive the objects they reference. Preserve shutdown
ordering so pending callbacks cannot access destroyed state.

Do not introduce blocking I/O, synchronous waits, or sleeps into asynchronous callbacks. Processor-only state does not need a mutex as long as every access is actually serialized by its owning processor thread. Conversely, do not remove necessary synchronization just because the code is performance-sensitive.

### Packet Ownership and Parsing

Packets may come from pools rather than ordinary heap allocation. Preserve the ownership contract of packet-processing results:

- `DROP_PACKET`: return the packet to its pool.
- `ENQUEUE_PACKET`: return the packet to the processing queue.
- `CONTINUE_PACKET`: leave the packet with the media object for later processing.

Verify the complete caller/callee path when changing these results. Avoid double returns, access after a packet has been returned or transferred, and `delete` on pool-owned packets.

Treat network input as untrusted. Validate lengths before reads, writes, pointer arithmetic, or casts to protocol structures. A `reinterpret_cast` does not prove that enough bytes are present or that the address is suitably aligned. Account for byte order, padding, and each individual block's length in compound RTCP. Reject malformed or truncated input without reading beyond the packet.

Prefer to overlay an existing protocol structure on the packet buffer if its layout matches the wire format and the buffer meets the alignment and object lifetime requirements. Use `std::memcpy` to read a field or header if a direct overlay is not possible.

Convert multibyte protocol fields to host byte order at the parsing boundary and keep decoded values in host order. Convert back at serialization. Do not retain raw network-order headers as decoded object state; raw packet buffers still contain wire bytes.

### Time and Hot Paths

Do not mix monotonic time, wall-clock time, and RTP/NTP timestamps. Use existing `timespec_now*` helpers for monotonic time and make units explicit in names such as `_ms`, `_us`, and `_bps`. Prefer caller-supplied time in testable algorithms rather than internal clock reads or tests that depend on sleeping.

When `process_packet()` receives a monotonic `now` from its caller, reuse it throughout packet handling and pass it to callees that need the same time reference. Do not read the clock again to obtain another timestamp for the same processing step.

Hot paths include per-packet processing, feedback handling, and frequent timer callbacks. New allocations, locks, syscalls, copies, reference-count operations, and verbose logging on these paths require justification. Keep queues, histories, and caches bounded; missing feedback or malformed traffic must not cause unbounded memory growth.

Avoid logging every packet or every rejection of malformed input. Prefer counters or bounded diagnostics; reserve unsampled `LOG_*` calls for genuinely rare events. The `LOG_*_QUIET*` macros in `source/logger/logger.h` sample by occurrence, not by time, and use a non-atomic counter at the call site. Use them only where calls to that site are serialized; otherwise use thread-safe counters or rate-limited diagnostics.

## Building and Testing

Follow the shared Running Builds and Tests rules before using these commands.

**Build unit tests only with `make unit-tests` from the repository root.**
Do not invoke `cmake`, `cmake --build`, a compiler, or make inside a build directory directly to build tests. Do not create alternative test build directories. The Makefile is the supported entry point and preserves the project's build setup.

CI also runs `make cpplint` and `make cppcheck`. `make cppcheck` builds the release configuration first.

Build all unit tests with `MSAN=ON`, as in CI. Despite its name, this flag enables ASan/UBSan, not MemorySanitizer. Run tests through CTest, not the GoogleTest binary directly. `ASAN_OPTIONS=detect_leaks=0` disables leak detection, not other sanitizer diagnostics.

```bash
# Build only; this command does NOT execute tests.
make unit-tests MSAN=ON

# Run the full CTest suite without additional filters, as in CI.
ASAN_OPTIONS=detect_leaks=0 /usr/local/cmake/bin/ctest --test-dir ./cmake-build-unit-tests/ --timeout 60 --output-on-failure

# Or run only the affected suite.
ASAN_OPTIONS=detect_leaks=0 /usr/local/cmake/bin/ctest --test-dir ./cmake-build-unit-tests/ --timeout 60 --output-on-failure -R '^actual_suite_name\.'
```

Replace `actual_suite_name` with a real suite name from `test/`. A successful build is not evidence that tests have passed. Check CTest's exit status and results when a test run is approved. A build request alone does not authorize test execution.

- Use existing `make debug` or `make release` targets when validating changes to the production build.
- When the user explicitly requests new unit tests, add a minimal regression test to an existing GoogleTest suite when practical. Test observable behavior, not incidental implementation details. Include malformed/truncated input for parsers and boundary values for sequence-number or time logic.
- Do not run `make clean` casually: it deletes all `cmake-build-*` directories. Do not change or bypass the Makefile merely to work around missing dependencies. Report the exact failing command and environmental blocker instead.
- Report build and test execution separately, including commands, results, and relevant paths that remain untested. Do not mark a skipped or blocked check as passed.
- Documentation-only changes do not require compiling C++ or running unit tests.
