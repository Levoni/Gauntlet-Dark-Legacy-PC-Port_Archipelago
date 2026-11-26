## Jira: ensure work is tracked by a ticket

Before starting work, ensure there is a Jira user story associated with the work.

If the user supplies an existing Jira ticket key (for example, `ARCH-1234`):

- Verify that the ticket exists using the Jira REST API against `experityhealth.atlassian.net`.
- Use that existing ticket for the work instead of creating a new Jira ticket.
- Use the supplied issue key as the Jira ticket in commit messages (`Jira: ARCH-1234`).
- If the supplied ticket cannot be found or accessed, inform the user rather than automatically creating a replacement ticket.

If the user does **not** supply an existing Jira ticket:

- Create a Jira user story using the Jira REST API (`POST https://experityhealth.atlassian.net/rest/api/3/issue`).
- The domain is **`experityhealth.atlassian.net`** — NOT `experity.atlassian.net`.
- Use the returned issue key (for example, `ARCH-1234`) as the Jira ticket in commit messages (`Jira: ARCH-1234`).
- See #[[file:AGENT-ENVIRONMENT.md]] for the Jira team, project key, and API token type.

Authenticate with `$JIRA_EMAIL` and `$JIRA_API_TOKEN`. Check the **Workspace machine** section of #[[file:AGENT-ENVIRONMENT.md]] to determine the OS, then load credentials accordingly:

- **Linux/Mac**: credentials are stored in `~/.zshrc`. Run `source ~/.zshrc` first if the vars are not set in the current shell.
- **Windows**: credentials are stored as environment variables. Check with `$env:JIRA_EMAIL` and `$env:JIRA_API_TOKEN` in PowerShell. If unset, ask the user to provide them or set them via `$env:JIRA_EMAIL = "..."` / `$env:JIRA_API_TOKEN = "..."` for the current session, or persist them in the PowerShell profile (`$PROFILE`) for future sessions.

## Architecture standards

Experity's architecture standards live in the private `Experity/architecture-hub` repo under `docs/standards/`. Before non-trivial changes, list them and pull only what applies:

1. List all standards with their titles:
   ```bash
   for f in $(gh api repos/Experity/architecture-hub/contents/docs/standards --jq '.[] | select(.type=="file") | .name'); do
     title=$(gh api repos/Experity/architecture-hub/contents/docs/standards/$f \
       -H "Accept: application/vnd.github.raw" | sed -n 's/^title: *"\(.*\)"$/\1/p' | head -1)
     echo "$f — $title"
   done
   ```
2. Fetch the full file only for standards that match the work:
   ```bash
   gh api repos/Experity/architecture-hub/contents/docs/standards/<file>.md \
     -H "Accept: application/vnd.github.raw"
   ```

## Git workflow

Use feature branches with Git Worktrees off the default branch. One conventional commit per PR (e.g. `feat: add patient search filter`). Rebase onto the latest default branch before PR. Remove worktree after merge.

## QA review: required before opening a PR

Before opening any PR, run an independent QA review using the `qa-review` skill. The QA reviewer did not implement the feature — their job is to try to break it.

Provide the QA reviewer with:

- Acceptance criteria from the Jira story
- The diff against the default branch (e.g. `git diff origin/HEAD...HEAD`)
- The test files written

All `critical` and `high` findings must be resolved or explicitly accepted with written rationale before the PR is opened. Update the PR template's QA Review section with findings count, resolved count, and any accepted risks.

## Pull requests

Always use `gh pr create --fill` (gh targets the repo's default base branch). Use `--body` for custom descriptions. Never just print a URL.

## Complexity: max 10

ESLint enforces `complexity: 10`. Each `if`/`else if`/ternary/`&&`/`||`/`case`/`for`/`while`/`catch`/`?.` counts +1. Stay under by extracting sub-components, helper functions, and lookup objects.

## Prisma migrations

Always use `prisma migrate dev` — never `prisma db push`. Never edit applied migrations. Commit migration files with schema changes.

## CI/CD

CI workflows are provisioned per repository by the Architecture Hub golden path — they are not shipped by this kit. The standards below are the bar those pipelines enforce, and you should verify them locally before opening a PR regardless of where they run.

## TypeScript: must compile

Run `npm run type-check` to check the entire project. Fix all type errors. Re-run to confirm clean.

## Test coverage: 85% minimum

Run your project's coverage script and ensure lines, functions, branches, and statements each meet the 85% threshold. Write or update tests for any new or changed logic in touched files. Re-run to confirm all thresholds pass.

## Existing tests are the API contract

Changing an existing test to make it pass is a breaking API change. Do not modify, delete, skip, or weaken one without asking the developer to reply with **"I UNDERSTAND — this is a breaking change."** Nothing softer counts. On confirmation, touch only the listed tests and flag the break in the PR description.

## QA and Product Verification

Before writing code, derive test cases from acceptance criteria. For each acceptance criterion in the Jira story or PRD:

- **Criterion**: The specific acceptance criterion
- **Test strategy**: How it will be verified (unit test, E2E test, manual verification)
- **Type**: Automated or manual
- **Result**: Pass/fail status

Every feature must have tests covering:

- **Happy path**: Expected user flow with valid inputs
- **Negative cases**: Invalid inputs, error conditions, validation failures
- **Edge cases**: Boundary values, empty states, maximum limits
- **Permissions**: Authorization checks when relevant
- **Regressions**: Existing behavior that could break

The goal is to turn acceptance criteria into verifiable test coverage before implementation begins.

## ESLint: must pass

Run `npm run lint` to check the entire project (all files, not just touched ones). Fix all errors and warnings. Re-run to confirm clean. Never add `eslint-disable` without justification.

## Dependency audit: no high-severity vulnerabilities

If adding or updating dependencies, run `npm audit --audit-level=high` and resolve any high-severity vulnerabilities before pushing.

## Documentation

Check `docs/`, `adrs/`, `*_PLAN.md`. Update anything referencing changed behavior/APIs/models. Mark completed plan steps as done.

## Prettier: must pass

Run your project's format script to format the entire project, then its format-check script to confirm clean (all files, not just touched ones).

## Commit messages: conventional commits

Use conventional commits (e.g. `feat:`, `fix:`, `test:`, `docs:`, `chore:`). Every commit must include a ticket reference in the body: `Jira: ARCH-1234`. Ask the user for the ticket number if not provided.

## Infrastructure

- CloudFormation templates must pass `aws cloudformation validate-template`.
- Use GitHub OIDC for AWS authentication (no static credentials).
- Tag all resources with project, environment, and owner.
- Use change sets for production updates — never direct `update-stack`.