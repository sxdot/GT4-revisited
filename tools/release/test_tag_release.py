"""Offline tests for tagged releases. Run with python3 tools/release/test_tag_release.py."""

import contextlib
import hashlib
import io
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import release_gate as gate
import tag_release as release


def unassigned(name):
    return dict(id=1, name=name, conclusion="cancelled", runner_id=0, runner_name="",
                labels=["macos-15"], steps=[])


SHORTAGE = [dict(annotation_level="failure", message=gate.NO_RUNNER),
            dict(annotation_level="notice", message=gate.CAPACITY)]


class GateTests(unittest.TestCase):
    def test_mac_package_is_the_only_mac_requirement(self):
        jobs = [dict(name=n, conclusion="success") for n in gate.REQUIRED]
        test = dict(name="desktop (macos-15)", status="queued", conclusion=None)
        package = unassigned(gate.MAC_PACKAGE)
        self.assertTrue(gate.package_jobs("repo", jobs + [test, package | dict(conclusion="success")]))
        with self.assertRaises(SystemExit):
            gate.package_jobs("repo", jobs + [test | dict(conclusion="success"), package | dict(conclusion=None)])


    @patch.object(gate, "api", return_value=SHORTAGE)
    def test_tag_jobs(self, api):
        jobs = [dict(name=n, conclusion="success") for n in gate.REQUIRED]
        with self.assertRaises(SystemExit):
            gate.package_jobs("repo", jobs)
        jobs.append(unassigned(gate.MAC_PACKAGE))
        self.assertFalse(gate.package_jobs("repo", jobs))
        jobs[-1]["conclusion"] = "success"
        self.assertTrue(gate.package_jobs("repo", jobs))
        for state in (None, "failure", "cancelled", "skipped", "success"):
            self.assertTrue(gate.package_jobs("repo", jobs + [dict(name="ios", conclusion=state)]))
        for idx in range(len(jobs)):
            failed = jobs.copy()
            failed[idx] = jobs[idx] | {"conclusion": "failure", "runner_id": 24, "labels": ["macos-15"]}
            with self.assertRaises(SystemExit):
                gate.package_jobs("repo", failed)

    @patch.object(gate, "api", return_value=SHORTAGE)
    def test_no_exemption_for_other_cancellations_or_failures(self, api):
        job = unassigned(gate.MAC_PACKAGE)
        for change in [dict(steps=[{"conclusion": "failure"}]), dict(runner_id=25),
                       dict(runner_name="studio"), dict(labels=["self-hosted", "tt-rspec-macos"]),
                       dict(conclusion=None), dict(conclusion="skipped")]:
            self.assertFalse(gate.capacity_only("repo", job | change))
        api.assert_not_called()
        for annotations in ([], SHORTAGE[:1], SHORTAGE[1:], SHORTAGE + [
                dict(annotation_level="failure", message="Build failed")]):
            api.return_value = annotations
            self.assertFalse(gate.capacity_only("repo", job))

class ReleaseTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.enterContext(contextlib.redirect_stdout(io.StringIO()))
        self.api = self.enterContext(patch.object(release, "api", return_value={"sha": "abc"}))
        self.existing = self.enterContext(patch.object(release, "existing_assets", return_value=None))
        self.run = self.enterContext(patch.object(release.subprocess, "run"))

    def packages(self, name, mac, omit=None):
        directory = self.root / name
        directory.mkdir()
        files = release.REQUIRED | ({release.MAC} if mac else set())
        for file in files - {omit}:
            (directory / file.replace("tt-rspec-", "tt-rspec-0.1.0-")).write_text(file)
        release.prepare(directory, "v0.1.0", mac)
        return directory

    def finish(self, directory):
        release.finish(directory, "owner/repo", "v0.1.0", "abc")

    def test_draft_then_append_and_retry(self):
        partial = self.packages("first", False)
        (self.root / "RELEASE.md").write_text("# Tourist Trophy R-Spec 0.1.0\n")
        with contextlib.chdir(self.root):
            self.finish(partial)
        create = self.run.call_args.args[0]
        self.assertEqual(create[:4], ["gh", "release", "create", "v0.1.0"])
        self.assertIn("--draft", create)
        self.assertNotIn(release.MAC, (partial / release.SUMS).read_text())
        existing = {p.name: "sha256:" + release.digest(p) for p in partial.iterdir()}
        self.existing.return_value = existing
        self.run.reset_mock()
        self.finish(partial)
        self.run.assert_not_called()

        complete = self.packages("retry", True)
        self.finish(complete)
        uploads = [call.args[0] for call in self.run.call_args_list]
        self.assertEqual([cmd[4].name for cmd in uploads], [release.MAC, release.SUMS])
        self.assertNotIn("--clobber", uploads[0])
        self.assertIn("--clobber", uploads[1])
        for line in (complete / release.SUMS).read_text().splitlines():
            checksum, name = line.split()
            self.assertEqual(checksum, hashlib.sha256(name.encode()).hexdigest())

        # The Mac upload finished but the manifest update was interrupted.
        self.run.reset_mock()
        existing[release.MAC] = "sha256:" + release.digest(complete / release.MAC)
        self.finish(complete)
        self.run.assert_called_once()
        self.assertEqual(self.run.call_args.args[0][4], complete / release.SUMS)
        self.run.reset_mock()
        existing[release.SUMS] = "sha256:" + release.digest(complete / release.SUMS)
        self.finish(complete)
        self.run.assert_not_called()

    def test_playtest_and_incorrect_versions_refused(self):
        for name in ("tt-rspec-0.1.0-android-playtest.apk", "tt-rspec-0.2.0-quest.apk"):
            directory = self.root / name
            directory.mkdir()
            (directory / name).write_text("wrong")
            with self.assertRaises(SystemExit):
                release.prepare(directory, "v0.1.0", False)

    def test_missing_artifacts_changed_binaries_and_moved_tag(self):
        for file in (release.MAC, "tt-rspec-windows-x64.zip", "tt-rspec-quest.apk"):
            with self.assertRaises(SystemExit):
                self.packages(file, True, omit=file)
        directory = self.packages("complete", True)
        self.existing.return_value = {n: "sha256:wrong" for n in release.REQUIRED}
        with self.assertRaises(SystemExit):
            self.finish(directory)
        self.existing.return_value = None
        self.api.return_value = {"sha": "different"}
        with self.assertRaises(SystemExit):
            self.finish(directory)
        self.run.assert_not_called()


if __name__ == "__main__":
    unittest.main()
