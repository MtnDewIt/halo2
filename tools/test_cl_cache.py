import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

import cl_cache


class StoreTest(unittest.TestCase):
    def test_a_file_that_another_job_reads(self):
        with tempfile.TemporaryDirectory() as work:
            path = Path(work) / "files" / "name"
            cl_cache.store(path, lambda p: p.write_text("digest"))
            with open(path):  # Windows refuses to replace it
                cl_cache.store(path, lambda p: p.write_text("digest"))
            with patch("cl_cache.os.replace", side_effect=PermissionError):  # the same on other systems
                cl_cache.store(path, lambda p: p.write_text("digest"))
            self.assertEqual([p.name for p in path.parent.iterdir()], ["name"])
            self.assertEqual(path.read_text(), "digest")

    def test_other_errors_stop_the_job(self):
        with tempfile.TemporaryDirectory() as work, patch("cl_cache.os.replace", side_effect=FileNotFoundError), \
                self.assertRaises(FileNotFoundError):
            cl_cache.store(Path(work) / "name", lambda p: p.write_text("digest"))


if __name__ == "__main__":
    unittest.main()
