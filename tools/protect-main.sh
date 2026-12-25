#!/usr/bin/env bash
# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only
#
# protect-main.sh [status]: the rules of the branch main on GitHub, and of the release workflow.
#
#   - What gets into main comes by a pull request that the owner in .github/CODEOWNERS has approved. A new push takes the approval back,
#     and what reviewers asked has to be settled.
#   - Admins may merge without it. Everybody else can't.
#   - Nobody can force a push to main or delete it.
#   - Each run of the release workflow waits for the owner's yes before it gets the certificate.
#
# GitHub has these rules for public repositories, and for private ones with GitHub Pro. It takes gh, signed in as an admin.
set -euo pipefail
cd "$(dirname "$0")/.."
repo=$(gh repo view --json nameWithOwner --jq .nameWithOwner)
if [ "${1:-}" = status ]; then
  gh api "repos/$repo/branches/main/protection" --jq '{reviews: .required_pull_request_reviews.required_approving_review_count,
    owner: .required_pull_request_reviews.require_code_owner_reviews, admins_too: .enforce_admins.enabled, force: .allow_force_pushes.enabled, delete: .allow_deletions.enabled}'
  exit
fi
gh api -X PUT "repos/$repo/branches/main/protection" --input - > /dev/null <<'JSON'
{
  "required_pull_request_reviews": {
    "required_approving_review_count": 1,
    "require_code_owner_reviews": true,
    "dismiss_stale_reviews": true
  },
  "required_status_checks": null,
  "enforce_admins": false,
  "restrictions": null,
  "required_conversation_resolution": true,
  "allow_force_pushes": false,
  "allow_deletions": false
}
JSON
# The repository may be an organization's. The person who says yes is the one in CODEOWNERS.
owner=$(gh api "users/$(sed -n 's/^\* *@\([^ ]*\).*/\1/p' .github/CODEOWNERS)" --jq .id)
gh api -X PUT "repos/$repo/environments/release" --input - > /dev/null <<JSON
{ "reviewers": [{ "type": "User", "id": $owner }], "deployment_branch_policy": { "protected_branches": true, "custom_branch_policies": false } }
JSON
bash "$0" status
