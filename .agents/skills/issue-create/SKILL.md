---
name: issue-create
description: >-
  Draft and, only if the user has write access to moose, open a GitHub issue on idaholab/moose that follows
  the repository's issue templates (feature request or bug report). If the user does not have write access, only provide the text to input in the online interface.
  Use when someone asks to create, open, or file a MOOSE issue, or when a commit or pull request needs an issue to
  reference and none exists yet.
---

# Creating a MOOSE issue

MOOSE issues follow the forms in `.github/ISSUE_TEMPLATE/`. `gh issue create` bypasses those
forms, so reproduce their section headings and labels in the issue body yourself. Read the
template files before drafting; they are the source for the headings and labels below, and they
win if they have changed.

## Step 1 - Check for an existing issue

Search open and closed issues for the same subject (`gh issue list -R idaholab/moose --search
'<terms>' --state all`). If one already covers it, return its number instead of filing a
duplicate.

## Step 2 - Pick the template

- `feature-request.yml` ("Feature or Enhancement Request", label `T: task`): new capability,
  enhancement, refactor, changed default, cleanup, or documentation work. Most issues filed
  alongside a pull request are this kind.
- `bug-report.yml` ("Bug Report", labels `T: defect` and `P: normal`): existing behavior is
  wrong and can be reproduced. A missing feature is not a bug.
- Questions go to GitHub Discussions, not issues.

## Step 3 - Draft the body

Use the template's field labels as `###` headings, in the template's order, and fill every
required field. The form's optional diagnostics field may be omitted.

Feature request:

```
### Motivation

### Design

### Impact
```

Bug report:

```
### Bug Description

### Steps to Reproduce

### Impact
```

Write the content under the contribution-material rules in AGENTS.md section 9: lead with the
problem and why it matters, keep it concise, preserve exact class, parameter, and command names,
and state numbers a reader can check. Under Impact, say whether existing APIs, defaults, or input
syntax change.

Add a component label (`C: <Area>`, e.g. `C: TestHarness`, `C: Modules/Heat Transfer`) when the
area is clear; list existing labels with `gh label list -R idaholab/moose --limit 300`.

## Step 4 - Approval, then only publication if user has write access

Show the title, labels, and body, and wait for explicit approval before creating the issue.

Determine write access by querying it, never by inferring it from the remote URL, the current
branch, or the ability to push a branch:

```bash
gh api repos/idaholab/moose --jq .permissions.push
```

`true` means the account can publish the issue with its labels. On `false`, or if the command
fails, treat the user as lacking write access.

If the user does not have write access to the moose repository:

Ask the user to create the issue on the issues page on the repository. You can give them
the link: https://github.com/idaholab/moose/issues

Alternatively, if the user has write access to moose,
create it with every label the chosen template declares, plus the component label. `gh issue
create` applies no labels of its own, so an issue filed without these `--label` flags lands
untyped; never create one that way.

Feature or enhancement request:

```bash
gh issue create -R idaholab/moose --title '<title>' --label 'T: task' --label 'C: <Area>' \
  --body-file <file>
```

Bug report:

```bash
gh issue create -R idaholab/moose --title '<title>' --label 'T: defect' --label 'P: normal' \
  --label 'C: <Area>' --body-file <file>
```

Choose a different `P:` priority than `normal` only when the severity warrants it and say why.
A 'P: safety related' label requires an explicit human signoff, and the issue must tag @idaholab/moose-ccb
in its body.

Return the issue URL. When the issue backs a commit or pull request, reference it as `Refs #<n>`
or `Closes #<n>` there.
