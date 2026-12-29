
# Project Instructions for GitHub Copilot

## 1. Project Overview

This is a C99 educational DoIP Gateway and Tester Simulator project.

The primary protocol reference is ISO 13400-2:2019.

The project implements selected DoIP functionalities for learning
and demonstration purposes. Do not claim full ISO compliance.

## 2. Protocol References

The project maintains the following local ISO 13400 standard documents:

- `docs/standards/ISO 13400-1-2011.pdf`
- `docs/standards/ISO 13400-2-2019.pdf`
- `docs/standards/ISO 13400-3-2016.pdf`
- `docs/standards/ISO 13400-4-2016.pdf`

ISO 13400-2:2019 is the primary reference for DoIP protocol
implementation and protocol behavior verification.

Use other parts of the ISO 13400 series as supplementary references
when their scope is relevant to the implementation.

Before implementing or modifying protocol behavior:

- Inspect the relevant standard document.
- Verify applicable requirements, tables, figures, and message formats.
- Record standard part, edition, clause number, requirement ID,
  table number, or figure number where applicable.
- Clearly distinguish ISO requirements, project-specific decisions,
  and unverified assumptions.
- Never invent standard requirements or response code mappings.
- Never claim full ISO compliance or certification.

The ISO PDF documents are local reference materials.
Do not commit or upload these copyrighted documents.

## 3. Coding Rules

- Use C99 only.
- Do not use C++ or Python in the project implementation.
- Do not use C bitfields.
- Use fixed-width integer types from `<stdint.h>`.
- Use explicit Big-Endian encoding and decoding.
- Follow the existing `doip_result_t` error handling convention.
- Check buffer capacities and payload lengths before accessing memory.
- Avoid unnecessary dynamic memory allocation.
- Keep protocol logic independent from Windows-specific socket code.

## 4. Architecture

- Keep protocol codecs, Gateway Core, state management,
  TCP transport, and Tester Simulator clearly separated.
- Reuse existing modules and APIs whenever practical.
- Do not introduce unnecessary frameworks or dependencies.
- Do not introduce multi-client concurrency, asynchronous I/O,
  or complex buffering without a demonstrated requirement.

## 5. Development Workflow

- Inspect existing source code, headers, tests, and documentation
  before making changes.
- Understand the existing call chain before modifying interfaces.
- Implement changes incrementally.
- Add or update tests for every meaningful behavior change.
- Preserve existing functionality unless the task explicitly
  requires changing it.
- Do not modify unrelated files.
- Do not commit changes unless explicitly requested.

## 6. Testing

- Build and run relevant tests after implementation.
- Run the full CTest suite when appropriate.
- Distinguish between tests actually executed and tests
  that are only planned.
- Do not claim a successful build or test without executing it.

## 7. Documentation

- Keep README.md consistent with the actual implementation.
- Update design documents when protocol behavior or architecture changes.
- Document important design decisions and limitations.
- Do not claim official ISO conformance or certification.

## Documentation and Comment Language

- All project documentation must be written in English.
- All source code comments must be written in English.
- All technical explanations, design documents, test descriptions, and README files must be written in English.
- Use professional automotive software engineering terminology.
- Preserve ISO 13400 terminology and references accurately.
- Do not introduce Chinese text into project files unless explicitly requested.
