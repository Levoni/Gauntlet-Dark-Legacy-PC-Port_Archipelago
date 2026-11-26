## Skills Workflow Summary

The AI Native flow turns a rough idea (or Jira ticket) into shipped, QA'd code through a chain of skills, wrapped in standing governance rules. The table below lists every skill currently under `Agent Skills/` and where it fits.

| Stage | Skill | Purpose |
|-|-|-|
| 1. Idea | **intent-refiner** | Turn a rough idea into a clear, implementation-agnostic `intent.md`, using the Bug/Feature/Product templates and a focused clarification workflow |
| 1. Idea (from Jira) | **jira-to-intent** | Fetch an existing Jira ticket and turn it into the same `intent.md`, reusing intent-refiner's templates, principles, and clarification workflow |
| 2. Spec | **intent-to-spec** | Turn `intent.md` into a detailed `Spec.md` (or `Spec-Overview.md` + per-subsystem specs), covering behavior, UX, requirements, data, architecture, security, reliability, and acceptance criteria |
| 3. Spec QA | **ambiguity-gap-detector** | Collaboratively review the spec for ambiguity, contradictions, gaps, undefined terms, and untestable requirements, resolving them before planning (invoked by intent-to-spec when more than low-impact unknowns remain) |
| 4. Plan | **writing-plans** | Convert the de-risked spec into a bite-sized, file-by-file, TDD implementation plan |
| 5. Build | **subagent-driven-development** | Execute the plan by dispatching a fresh subagent per task, with a two-stage review (spec compliance, then code quality) after each |
| 6. Verify | **qa-review** | Adversarial, independent post-build QA review against acceptance criteria, the diff, and the tests before a PR opens |
| 7. Ship fixes | **fix-ci-failures** | Diagnose and fix failing CI checks on the PR using the `gh` CLI |
| Orient (whole repo) | **codebase-mapper** | Map an existing codebase's architecture, technologies, and conventions into a durable `CODEBASE_MAP.md` so planning/implementation has context |
| Orient (one feature) | **focused-investigation** | Read-only, narrow investigation of the specific files, execution paths, data, and dependencies for a single feature — never maps the whole repo or modifies code |
| Reference | **cloudformation-best-practices** | Standalone reference skill for writing/reviewing AWS CloudFormation templates — consulted whenever IaC is touched, not a pipeline step |

**Overall flow:** idea (or Jira ticket) → intent → spec → de-risk spec → plan → implement via subagents → adversarial QA → PR → fix CI → done.

## Guideline

**Agent.md** - Guides the agent for each invocation with standards and best practices

## Intent Template

**Note** - Should be baked into the intent-refiner skill so if these change in the future the skill will need to be updated

**Intent**

* basic: General most basic intent template
* bug: Intent template focused on bug fixes
* feature: Intent template focused on creating a feature
* Product: Intent template used when creating a new system or product