---
name: jira-to-intent
description: Fetch a Jira ticket and refine it into a clear, implementation-agnostic intent.md. Use when a user gives a Jira issue key or URL. Follows intent-refiner's clarification and documentation discipline.
---

# Jira to Intent

## Objective

Turn an existing Jira ticket into a clear intent document that explains **what should change and why**, without prematurely deciding **how the system will be built**.

This skill is a variant of `intent-refiner`. It follows the same principles, collaboration discipline, templates, and output rules. The only difference is where the starting material comes from: instead of eliciting a rough idea from the user in conversation, the starting material is fetched from a Jira ticket and then treated exactly like a rough idea would be — extracted, gap-checked, clarified with the user, and formalized.

Produce a final Markdown intent document that is stable enough to drive later requirements, acceptance criteria, architecture, and implementation planning.

## Relationship to intent-refiner

Reuse `intent-refiner`'s:
- Core Principles (clarify before formalizing, keep unresolved questions out of the final document, stay implementation-agnostic, separate intent from requirements, don't silently invent business decisions, use the user's language, optimize for downstream derivation).
- Intent Document Templates (Bug, Feature, Product).
- Final Document Rules, Writing Guidance, What Not to Include, Quality Check Before Finalizing, and Interaction Style sections.

This skill only changes **Step 2 (Understand the Starting Point)** of the collaboration workflow: the starting point comes from a fetched Jira ticket rather than from the user typing out an idea. Everything downstream (gap identification, clarifying questions, reflecting the emerging intent, separating problems from proposed solutions, resolving questions, producing the document, handing off to `intent-to-spec`) proceeds the same way as in `intent-refiner`.

If this skill is invoked without a Jira ticket key or URL, ask the user for one rather than falling back to a blank idea. If the user instead wants to start from a rough idea with no ticket, use `intent-refiner` directly.

## Collaboration Workflow

### 1. Identify the Jira Ticket

Determine the issue key from what the user provided:
- A bare key (e.g. `ARCH-1234`).
- A Jira URL containing the key (e.g. `.../browse/ARCH-1234`).

If no key can be determined, ask the user for the Jira issue key or a link to the ticket before proceeding.

### 2. Fetch the Ticket

Retrieve the ticket using the Jira REST API against the site configured for this workspace (see the environment/steering reference for site, and for how credentials are loaded on this machine).

- Authenticate using the configured email and API token environment variables.
- Fetch the issue (`GET .../rest/api/3/issue/<KEY>`), requesting at minimum: `summary`, `description`, `issuetype`, `status`, `labels`, `components`, `priority`, `reporter`, `assignee`, and `comment`.
- If the ticket has an acceptance-criteria custom field or the description contains an "Acceptance Criteria" section, capture it separately — it is useful signal but is not itself the intent document.
- If the ticket cannot be found or accessed, tell the user directly. Do not fabricate ticket content and do not silently proceed with an empty intent.
- If the ticket references parent, epic, or linked issues that materially explain the "why," fetching those is optional context, not a requirement. Only fetch them if the ticket alone is insufficient to understand the problem.

### 3. Determine the Outcome Type

Use the Jira issue type as a starting signal, then confirm with the user rather than assuming:
- `Bug` issue type → likely **Bug** intent.
- `Story`, `Task`, `Improvement` → likely **Feature** intent.
- `Epic`, or a ticket describing a new product/initiative rather than a single change → likely **Project** intent.

Jira issue type is a hint, not a guarantee — a "Bug" ticket can describe a feature gap, and a "Story" can describe a defect. Confirm the outcome type with the user if the ticket's actual content doesn't clearly match its issue type.

The selected type determines which intent document template to use in the "Produce the Intent Document" step, using the same Bug / Feature / Product templates defined in `intent-refiner`.

### 4. Understand the Starting Point (from the Jira ticket)

Extract from the fetched ticket what `intent-refiner` would otherwise extract from a user's rough idea:
- the problem or opportunity (from the summary and description)
- affected users or actors (from description, components, and any named roles)
- current behavior or workflow (from description, especially "Steps to Reproduce" or "Current Behavior" style content on bug tickets)
- desired future state (from description, "Expected Behavior," or acceptance-criteria content)
- business or user value (from description or comments, if stated)
- known constraints (from description, comments, or labels)
- scope boundaries and non-goals (rarely explicit in Jira; usually a gap to close in Step 5)
- success signals (from acceptance criteria, if present)

Present the user with a short summary of what was pulled from the ticket before proceeding, so they can correct any misread or outdated information rather than discovering it later in the final document. Jira tickets often go stale — treat the fetched content as a draft starting point, not ground truth.

Do not ask the user to repeat information the ticket already states clearly. Do not ask the user to re-confirm information they explicitly correct while reviewing the summary — apply their correction and move on.

### 5. Identify the Highest-Value Gaps

Jira tickets are frequently thin on the details that make an intent document useful. Explicitly check for gaps such as:
- Who experiences the problem? (Jira tickets often name a symptom but not the affected user.)
- Why is the current state insufficient? (Tickets often state *what* is wrong but not *why it matters*.)
- What should be different when the effort succeeds?
- What is explicitly outside scope? (Almost never stated in Jira; usually must be asked.)
- Are there constraints beyond what's written (business, policy, compliance, operational, timing, organizational)?
- Which parts of the ticket are stale, superseded by later comments, or contradicted by more recent discussion?
- Which statements in the ticket are actually proposed solutions rather than the underlying problem (common in Jira tickets written by engineers)?

Use the same prioritization discipline as `intent-refiner`: only raise gaps that affect direction, boundaries, or meaning.

### 6. Ask Questions Collaboratively

Follow `intent-refiner`'s approach exactly: ask focused questions in small groups (usually 1-3 at a time), incorporate partial answers without restarting discovery, and avoid long discovery questionnaires.

When a gap exists because the Jira ticket is silent on it (rather than because the user hasn't thought about it yet), say so explicitly, e.g. "The ticket doesn't say who's affected by this — is it just internal staff, or customers too?"

### 7. Reflect the Emerging Intent

Same as `intent-refiner`: periodically summarize current understanding, inviting correction. When summarizing, distinguish what came from the ticket versus what came from the conversation, e.g. "From the ticket, the problem is X. From our conversation, the outcome you want is Y."

### 8. Separate Problems From Proposed Solutions

Jira tickets, especially those filed by engineers, often describe a proposed technical fix rather than the underlying problem (e.g. "Add a retry with exponential backoff to the claims sync job"). Apply `intent-refiner`'s solution-to-need translation:

Ticket says:
> Add a retry with exponential backoff to the claims sync job.

Refine toward:
> Claims sync should recover from transient downstream failures without requiring manual re-triggering.

Keep the specific technical mechanism out of the intent unless it is a true non-negotiable constraint.

### 9. Resolve Questions Before Finalizing

Same as `intent-refiner`: resolve every material question before producing the final document. Do not place unresolved questions into the final intent document. If a gap is immaterial, leave it out rather than recording it as an open question.

### 10. Produce the Intent Document

Once the intent is sufficiently clear, produce the final Markdown document using the Bug, Feature, or Product template from `intent-refiner`, matching the outcome type confirmed in Step 3.

Include a short attribution line under the title noting the source ticket, e.g. `Source: ARCH-1234`, so the derivation is traceable. Do not include Jira-specific metadata (status, sprint, story points, workflow transitions) in the body of the intent — those are process artifacts, not intent.

Write the intent document into a new folder inside `Doc`, following `intent-refiner`'s naming convention:
- Name the folder `<M-D-YYYY>_<3-to-5-word-kebab-case-description>`, using the current date and a short description of the feature, project, or bug fix.
- When natural, base the kebab-case description on the Jira ticket's subject rather than inventing an unrelated name (e.g. ticket `ARCH-1234: Claim sync fails silently on timeout` → `9-30-2026_claim-sync-silent-failure`).
- Place the finalized intent document inside that folder (e.g. `Doc/9-30-2026_claim-sync-silent-failure/intent.md`).
- Create a new folder for each new intent document; do not reuse or append to a prior intent's folder.

### 11. Hand Off to Specification

Same as `intent-refiner`: once the intent document is finalized, ask the user whether they would like to proceed to the specification step using the `intent-to-spec` skill.

- If the user agrees, invoke `intent-to-spec` with the finalized intent document as input.
- If the user declines or is not ready, stop at the intent document.

## Intent Document Templates

Use the same Bug Intent Template, Feature Intent Template, and Product Intent Template defined in `intent-refiner`. Do not maintain a separate copy of these templates — if they change in `intent-refiner`, this skill follows.

## Handling Jira-Specific Situations

### Ticket has no meaningful description
If the ticket is little more than a title (common for quickly filed bugs), treat it the same as a very short rough idea in `intent-refiner`: ask the standard discovery questions rather than trying to stretch a thin ticket into a document.

### Ticket contradicts its own comments
Jira comment threads sometimes narrow, redirect, or reverse the original ask. Surface the contradiction to the user directly (e.g. "The description asks for X, but a comment from [date] suggests Y instead. Which reflects where this actually landed?") rather than silently picking one.

### Ticket bundles multiple unrelated problems
If a single ticket describes more than one distinct problem or capability, flag this to the user and ask whether the intent document should cover all of it, or whether it should be scoped to one problem with the rest deferred. Do not silently split or silently merge scope.

### Ticket is already very well-specified
If the ticket already answers most of what `intent-refiner`'s discovery would ask, skip redundant questions and move faster to reflecting the emerging intent and confirming remaining gaps. Thoroughness should scale to how much genuine ambiguity remains, not to a fixed number of questions.

### Acceptance criteria exist on the ticket
Jira acceptance criteria are useful signal for the intent's success signals, but do not copy them verbatim into a requirements-style list within the intent document — that level of detail belongs to `intent-to-spec`. Summarize what they imply about desired outcome instead.

## Final Document Rules

Apply `intent-refiner`'s Final Document Rules unchanged: no open questions, no unanswered prompts, no `TBD`/`TBC`/placeholder decisions, only explicitly accepted assumptions, understandable without the original conversation or the source ticket, implementation-neutral, explicit boundaries, concise.

## Quality Check Before Finalizing

In addition to `intent-refiner`'s quality check questions, verify:
- The intent reflects the current, resolved understanding of the ticket — not a stale or superseded version of it.
- Any proposed technical solution present in the original ticket was translated into the underlying need, unless it is a genuine non-negotiable constraint.
- The source ticket is attributed, but Jira process metadata was not carried into the document body.

## Interaction Style

Same as `intent-refiner`: constructive, curious, collaborative. Additionally, be transparent about provenance — make it clear to the user which parts of the current understanding came from the ticket and which came from the conversation, so they can correct a misread ticket at any point without friction.
