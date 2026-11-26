---
name: codebase-mapper
description: Map and explain the architecture and conventions of an existing software codebase so other AI agents and developers can orient themselves without repeatedly rediscovering the repository. Use when exploring an unfamiliar application, onboarding to a repository, preparing implementation work, understanding where APIs, database models, repositories, dependency injection, feature flags, tests, jobs, integrations, and configuration live, identifying major technologies and frameworks, or creating or refreshing a durable CODEBASE_MAP.md for a large application or monorepo.
---

# Codebase Mapper

**Description:** Build a concise, evidence-backed map of an existing application so AI agents and developers can quickly understand its architecture, technologies, code organization, and implementation conventions without repeatedly rediscovering the repository.

Build a concise, evidence-backed map of an existing application. Optimize for reuse by future coding agents: explain where important concerns live, how the code is organized, and which patterns are actually used.

Do not attempt to document every file, endpoint, model, or test. Map the architecture, conventions, boundaries, and representative examples that let another agent navigate the system quickly.

## Core principles

- Inspect the codebase before describing it. Never invent architecture from naming conventions alone.
- Prefer evidence from source files, manifests, configuration, tests, and dependency declarations over README claims when they disagree.
- Cite concrete repository-relative paths for important findings.
- Distinguish verified facts from reasonable inferences. Label uncertain findings clearly.
- Prefer representative examples over exhaustive inventories.
- Preserve application terminology used by the repository.
- Treat generated code, vendored dependencies, build output, coverage output, and dependency folders as low-value unless they are architecturally relevant.
- For monorepos, map shared infrastructure first, then map each major application/package boundary separately.
- If an existing `CODEBASE_MAP.md` is present, verify and refresh it instead of blindly replacing it.

## Workflow

### 1. Establish the mapping scope

Determine the repository or application boundary to map.

If the repository contains multiple clearly independent applications, packages, or services, identify those boundaries before deep inspection. Ask the user which area matters only when the requested scope is materially ambiguous; otherwise map the repository at the appropriate high level.

Check for existing architecture documentation, ADRs, dependency manifests, workspace configuration, and an existing `CODEBASE_MAP.md`.

### 2. Build a structural inventory

Inspect the repository structure and identify the files and directories most likely to reveal architecture.

Prioritize:

- dependency and package manifests
- workspace or monorepo configuration
- application entry points
- framework configuration
- route/controller definitions
- schema, ORM, migration, or model directories
- repository/data-access layers
- dependency injection/container configuration
- feature flag integrations and wrappers
- test configuration and test directories
- background workers, schedulers, consumers, queues, or event handlers
- external integration clients
- environment/configuration handling
- CI/CD and deployment manifests when they reveal runtime topology

Do not recursively read the entire repository before forming hypotheses. Use targeted search to locate architectural signals, then inspect representative files to confirm them.

### 3. Identify the major technologies

Determine the major technologies actually used by the application. Include only technologies that materially affect how the system is built or operated.

Examples include:

- primary programming languages
- runtime/platform
- web/API frameworks
- frontend frameworks
- database engines
- ORMs or data-access libraries
- messaging/event systems
- dependency injection frameworks
- feature flag systems
- testing frameworks
- build/package tooling
- cloud/runtime infrastructure
- observability libraries when architecturally significant

For each major technology, provide evidence such as a manifest, import, configuration file, or initialization location. Do not treat a transitive dependency as an application technology without evidence that the application uses it directly.

### 4. Map the application's major concerns

Answer the following questions where applicable.

#### APIs

Identify:

- where API routes/endpoints are defined
- controller/handler conventions
- request/response validation patterns
- middleware or authorization placement
- how routes connect to application/business logic

Use representative paths and examples rather than listing every endpoint.

#### Database models and persistence

Identify:

- where models/entities/schema definitions live
- migration locations
- ORM or query technology
- database connection/configuration setup
- where persistence logic is separated from business logic

If there are multiple databases or data-access approaches, describe the boundary between them.

#### Repository and data-access patterns

Determine whether the system uses repositories, DAOs, services with embedded queries, active-record models, generated clients, or another approach.

Describe:

- where repository/data-access code lives
- naming conventions
- interface/implementation patterns
- transaction conventions if visible
- representative examples

Do not call something a "repository pattern" solely because a directory is named `repositories`; inspect the implementation.

#### Dependency injection

Identify how dependencies are created and supplied.

Look for:

- DI containers
- registration/bootstrap modules
- constructor injection
- factory functions
- service locators
- manual composition roots
- framework-provided injection

Explain the normal pattern a new component should follow and cite representative files.

#### Feature flags

Identify:

- the feature flag provider or custom implementation
- initialization/configuration
- wrappers or abstractions
- where flags are evaluated
- naming conventions or context construction if visible
- testing/mocking patterns for flags

If no feature flag mechanism is found, say `Not found in inspected scope` rather than assuming none exists.

#### Tests

Identify:

- unit, integration, end-to-end, contract, or other test categories
- where tests live
- naming conventions
- test frameworks
- fixtures/factories/mocks
- shared test setup
- how external dependencies are handled in tests

Explain the pattern a new test should usually follow.

### 5. Map additional architectural boundaries when present

Include other concerns when they materially affect implementation, such as:

- background jobs and schedulers
- event producers/consumers
- queues and messaging
- domain/service layers
- external API clients
- authentication and authorization
- caching
- configuration and secrets
- logging, metrics, and tracing
- deployment/runtime boundaries
- generated code or code-generation workflows

Do not force sections that do not apply.

### 6. Trace representative execution paths

For important application types, trace one or two representative flows end-to-end to validate the map.

Examples:

- HTTP route -> controller -> service -> repository -> database
- event consumer -> handler -> domain/service logic -> persistence
- scheduled job -> worker -> external integration
- frontend page -> client/service -> API

Use paths and component names to demonstrate how the layers actually connect. This step is important because folder structure alone may misrepresent runtime architecture.

### 7. Produce or refresh `CODEBASE_MAP.md`

Create a durable map using the structure in `references/codebase-map-template.md` as the default. Adapt sections to the repository rather than forcing irrelevant headings.

The map should be useful to a future AI coding agent without requiring it to repeat the initial architecture discovery.

Prefer statements such as:

> API routes are declared in `src/api/routes/` and delegate to controllers in `src/api/controllers/`. `src/api/routes/patient.ts` is representative.

Avoid vague statements such as:

> The project appears to use a standard API architecture.

### 8. Verify the map

Before finalizing:

- confirm important path references still exist
- confirm technology claims against manifests/imports/configuration
- verify at least one representative example for each major pattern
- check whether multiple conflicting patterns exist
- remove claims based only on assumptions
- identify areas that could not be verified because of missing access or incomplete scope

If the codebase contradicts existing documentation, describe the codebase behavior and note the documentation discrepancy.

## Updating an existing map

When `CODEBASE_MAP.md` already exists:

1. Read the current map first.
2. Verify high-value claims against the current code.
3. Inspect recently changed or relevant areas when change history is available.
4. Preserve still-valid explanations and repository terminology.
5. Correct stale paths, technologies, and patterns.
6. Add newly discovered architectural boundaries.
7. Remove obsolete details rather than accumulating historical clutter.

The map should describe the current codebase, not become a changelog.

## Evidence and confidence

For important architectural claims, include at least one repository-relative path.

Use these distinctions:

- **Verified**: directly supported by inspected code/configuration.
- **Inferred**: strongly suggested by multiple signals but not directly confirmed.
- **Not found in inspected scope**: targeted search did not locate the mechanism.
- **Not verified**: insufficient access or scope to make a determination.

Do not turn `Not found in inspected scope` into a definitive claim that a mechanism does not exist elsewhere in a large repository.

## Output quality

A strong codebase map enables a future agent to answer questions such as:

- Where should I add a new API endpoint?
- Where should a new database model or migration go?
- What data-access pattern should new code follow?
- How should a service receive dependencies?
- How should a feature flag be evaluated?
- Where should unit or integration tests be added?
- Which technologies and frameworks constrain the implementation?
- Which existing file is the best representative example to imitate?

Favor navigational and architectural usefulness over file-count completeness.

## Resources

Use `references/codebase-map-template.md` as the default structure for the durable codebase map. Adapt it to the system being inspected and omit non-applicable sections.
