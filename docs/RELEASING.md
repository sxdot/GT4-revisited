# Tourist Trophy R-Spec releases

Manual desktop builds and mobile playtests produce workflow artifacts. Only a public
`vX.Y.Z` tag push can create a release draft. Publication is manual.

## Before the first tag

1. Check that both engine revisions pinned in `engine/` are available from their public
   repositories. In a fresh clone, run `git submodule update --init --depth 1` and
   `git submodule status`. Keep the two pins unchanged throughout a release.
2. Enable GitHub Actions and allow the workflow to create drafts and attestations.
   Adding a Mac package after publication requires mutable releases. If releases are
   immutable, collect the Mac ZIP while the release is still a draft.
3. Set the Actions secrets `TTR_KEYSTORE_BASE64` and `TTR_KEYSTORE_PASSWORD` to the
   base64-encoded production keystore and its password. Use the alias `ttr` and the same
   password for the key. Keep an offline backup for future updates. See
   [Android release builds](../android/README.md#release-builds). Missing signing
   credentials block the draft. Both APKs must match the production certificate
   fingerprint in `tools/release/apk.sh`. The playtest application ID is never released.
4. Run both manual build workflows. Review the [release checks](GAME.md#release-checks)
   on the target devices. Test the release logic locally with Python 3.11 or newer
   using `python3 tools/release/test_tag_release.py`.

## Each version

Match the version in `tools/Game.cmake` and the first line of `RELEASE.md`, then push the
corresponding tag, for example `v0.1.0`. Each build job attests its own files
before upload, including desktop packages, the source archive and both signed APKs.
Review the draft's release notes and `SHA256SUMS` before publishing. Verify a download with
`gh attestation verify <file> --repo <owner>/<repository> --source-ref refs/tags/vX.Y.Z`.

Confirm local Mac tests passed before publishing. The tag's **desktop (macos-arm64)**
job builds, verifies and attests the Mac package. No separate macOS test job needs
to finish. The unsigned iOS build is advisory and can finish after publication.
Only a confirmed GitHub Mac capacity shortage can defer the Mac ZIP. The
workflow requires a runner acquisition error, a capacity notice and no assigned runner or
executed steps. Queued package jobs wait. Other package failures block the draft.

If the ZIP is pending, review the warning in the release job. You can publish the other
files first. Re-run **desktop (macos-arm64)** on the original tag run. The dependent
release job checks the tag and existing files, adds the attested ZIP and updates
`SHA256SUMS`. It preserves release notes and existing binaries. If only the checksum
upload failed, re-run **release** alone.

## Discord announcements
