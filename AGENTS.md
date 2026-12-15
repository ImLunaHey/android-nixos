# Project requirements

Build an independent native NixOS project for Pixel 6 (`oriole`) and Galaxy S10+
SM-G975F (`beyond2lte`). Android userspace is not part of the target system.

## Contributions

Use Conventional Commits for commit messages and pull request titles, for
example `feat(oriole): add display support` or `ci: validate PR titles`.
The `Validate PR title` workflow check accepts `feat`, `fix`, `docs`, `style`,
`refactor`, `perf`, `test`, `build`, `ci`, `chore` and `revert`, with an optional
scope and `!` for breaking changes. Use the PR title for squash merge commits.

## Recoverability

The owner requires a path back to stock Android on both phones. Read
`docs/recovery.md` before designing boot, storage, installation or flashing work.

- Preserve manufacturer bootloaders and their recovery/download entry paths.
- Do not repartition storage, replace bootloaders, downgrade firmware or modify
  device identity/calibration partitions as part of experimental NixOS installs.
- Prefer temporary RAM boot when verified for the exact device and image. It
  does not by itself prevent kernel/userspace writes or irreversible fuse changes.
- Before experimental flashing, require an exact-device restore procedure,
  compatible stock firmware saved off-device, verified checksums, personal-data
  backups and evidence that hardware recovery entry and host communication work.
  Record a successful stock restore rehearsal before declaring the path verified.
- Experimental write tools must use explicit device/partition allowlists, check
  image sizes and identity, and offer a read-only plan. Unknown state must stop
  the write. These tools have not been implemented yet.
- Never automatically relock a bootloader or assume a second slot is recoverable.
- Disclose irreversible changes before executing them. Samsung Knox cannot be
  reset by restoring Android; do not claim a return to pristine factory state.
- Work on documentation/builds is authorized; this recovery requirement does
  not itself authorize device wipes, unlocking, flashing or a restore rehearsal.

Do not describe a port as recoverable until it has been tested. There is no
absolute guarantee against hardware failure or corruption of the recovery path.
