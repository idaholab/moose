# Updating the base containers

`apptainer/mpi.def` builds on base images published by the separate
`idaholab/moose-containers` repository. `FROM_IMAGES` pins each variant by digest, and
the jinja comment directly above it lists the human-readable tag of each variant.

Update the containers only when the user asks for it. The user decides the scope: which
variants and toolchain versions move. Do not pick them.

## 1. Get and verify the staging build

Ask the user which staging build to use: a `moose-containers` PR, a `Build` run link, or
a date tag. Do not take the newest run; several land in one day. Read it with `gh`:

```bash
gh run view <run-id> --repo idaholab/moose-containers
```

Check that the run succeeded and its tags match what the user named. Show the user the
run, variants and digests before editing anything, and stop if they do not match.

## 2. Point `mpi.def` at the staging images

- In `FROM_IMAGES`, set each entry to
  `ghcr.io/idaholab/moose-containers/staging-moose-mpi-<variant>@sha256:<digest>`.
- Update the tag list in the comment above `FROM_IMAGES`.
- Only variants that already have a `FROM_IMAGES` entry get one; a run can publish images
  that `mpi.def` does not use.
- Commit as `Bump containers` with the branch's usual `refs` line. Say what moved and
  which toolchain versions were held back and why.

If a toolchain bump fails the downstream `moose-petsc` build, the fix is a pin in
`moose-containers`. Tell the user and let them rebuild the staging images.

## 3. Switch to production

Ask the user for the `Release` run link (a `workflow_dispatch` run on `main`). Never
start that workflow yourself; it publishes images.

The release retags each staging image and pushes it under a production name, so the
digests change and every entry must be rewritten.

1. Take each digest from the `docker push` line of the matching `release-*` job. The
   `Digest:` line printed earlier in the same job is the staging source; do not use it.

   ```bash
   gh run view <run-id> --repo idaholab/moose-containers --log | grep -E "digest: sha256:"
   ```
2. Confirm at least one digest against the registry. `skopeo` and `docker` may not be
   installed, so ask ghcr.io directly with an anonymous pull token:

   ```bash
   tok=$(curl -s "https://ghcr.io/token?scope=repository:idaholab/moose-containers/<image>:pull" \
         | python3 -I -c 'import sys,json;print(json.load(sys.stdin)["token"])')
   curl -sI -H "Authorization: Bearer $tok" -H "Accept: application/vnd.oci.image.index.v1+json, application/vnd.docker.distribution.manifest.list.v2+json, application/vnd.oci.image.manifest.v1+json, application/vnd.docker.distribution.manifest.v2+json" \
        https://ghcr.io/v2/idaholab/moose-containers/<image>/manifests/<tag> | grep -i docker-content-digest
   ```
3. In `FROM_IMAGES`, drop `staging-` from each name and replace the digest.
4. Commit as `Update containers to production versions` with the branch's usual `refs`
   line.

## 4. Verify and document

- `./scripts/versioner.py --verify upstream/devel`. `mpi.def` is influential for `mpi`, so
  `mpi` and its dependers show `CHANGE`.
- Tick "Use production images from moose-containers" on the PR's `## To do` list.
- Write the apptainer `moose-mpi` newsletter block (see `newsletter-and-pr.md`): which
  variants moved, whether compilers, MPI, CUDA and oneAPI changed, and any removed
  hardware support.
