"""A build's private vcpkg scratch stays short on Windows, so a deep checkout still builds."""
import pathlib
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[2] / "scripts"))
import devenv
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[2] / "scripts" / "netplay"))
import netplay_scene
import netplay_test

# The netplay build directory of the fork's CI checkout, where vcpkg's compiler check failed.
DEEP = pathlib.Path("D:/a/Gauntlet-Dark-Legacy-PC-Port_Archipelago/"
                    "Gauntlet-Dark-Legacy-PC-Port_Archipelago/build/netplay")
# The deepest path that check writes, below the buildtrees root.
CHECK_TAIL = ("vulkan-memory-allocator/x64-windows-static-rel/CMakeFiles/CMakeScratch/"
              "TryCompile-9sgvwf/CMakeFiles/cmTC_160cb.dir/manifest.res")


class ScratchTests(unittest.TestCase):
    def test_windows_scratch_is_short_and_one_per_build_directory(self):
        first = devenv.vcpkg_scratch(DEEP, windows=True)
        self.assertEqual(first.parent, pathlib.Path(tempfile.gettempdir()) / "gdl-vcpkg")
        self.assertEqual(first, devenv.vcpkg_scratch(DEEP, windows=True))
        self.assertNotEqual(first, devenv.vcpkg_scratch(DEEP.parent / "other", windows=True))

    def test_the_deepest_compiler_check_path_fits_well_under_max_path(self):
        old = DEEP / "vcpkg-buildtrees" / CHECK_TAIL
        self.assertGreater(len(str(old)), 240)  # the layout that failed
        # A runner's temporary directory is C:\Users\RUNNER~1\AppData\Local\Temp.
        runner_temp = "C:/Users/RUNNER~1/AppData/Local/Temp"
        with mock.patch.object(devenv.tempfile, "gettempdir", return_value=runner_temp):
            new = devenv.vcpkg_scratch(DEEP, windows=True) / "vcpkg-buildtrees" / CHECK_TAIL
        # Shorter than the same path in upstream's checkout, where this check passes.
        upstream = str(old).replace("_Archipelago", "")
        self.assertLess(len(str(new)), len(upstream))

    def test_elsewhere_the_scratch_stays_beside_the_build(self):
        self.assertEqual(devenv.vcpkg_scratch(DEEP, windows=False), DEEP)

    def test_options_name_both_roots_under_the_scratch(self):
        with mock.patch.object(devenv, "vcpkg_scratch", return_value=pathlib.Path("C:/t/abc")):
            options = devenv.vcpkg_scratch_options(DEEP)
        self.assertEqual(options, "--x-buildtrees-root=C:/t/abc/vcpkg-buildtrees;"
                                  "--x-packages-root=C:/t/abc/vcpkg-packages")


class NetplayBuildTests(unittest.TestCase):
    def test_both_netplay_builds_use_the_shared_scratch(self):
        with mock.patch.object(devenv, "vcpkg_scratch_options", return_value="OPTS") as options:
            for module, args in ((netplay_test, ()), (netplay_scene, (2,))):
                with self.subTest(module=module.__name__), \
                     mock.patch.object(module.devenv, "run") as run:
                    module.build(DEEP, *args)
                    self.assertIn("-DVCPKG_INSTALL_OPTIONS=OPTS", run.call_args_list[0].args[0])
        self.assertEqual(options.call_count, 2)


if __name__ == "__main__":
    unittest.main()
