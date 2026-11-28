"""Work around a dependency-solver crash in idf-component-manager 2.2.2.

That is the version in the pinned espressif/idf:v5.5 image. LVGL 9.6.0 declares
dependencies that only apply under a Kconfig condition, e.g.
``if: $CONFIG{LV_USE_FREETYPE} == True``. On a fresh solve, sdkconfig.json does
not exist yet. The manager catches the resulting MissingKconfigError for the
project's own manifests and re-runs once Kconfig is known. For a TRANSITIVE
dependency (LVGL is pulled in by the BSP and by esp_lvgl_port) the solver walks
every candidate version's dependencies and lets the error escape. CMake then
aborts.

This hook treats an unresolvable Kconfig condition as "not met", so the optional
dependency is skipped, which is correct for every option this project leaves
off. It only matters while dependencies are being SOLVED. Once a lock file is
committed, builds never solve, with or without the hook.

tools/idf.sh puts this directory on PYTHONPATH. Python imports sitecustomize
at startup, so the hook is installed in every interpreter the build starts. It
patches nothing until the component manager itself imports the module it fixes.
"""
import importlib.abc
import importlib.util
import sys

_TARGET = "idf_component_tools.manifest.models"


def _patch(models):
    from idf_component_tools.errors import MissingKconfigError

    cls = models.ComponentRequirement
    original = cls.meet_optional_dependencies

    def meet_optional_dependencies(self):
        try:
            return original.fget(self)
        except MissingKconfigError:
            return False

    cls.meet_optional_dependencies = property(meet_optional_dependencies)


class _Finder(importlib.abc.MetaPathFinder):
    def find_spec(self, name, path, target=None):
        if name != _TARGET:
            return None
        sys.meta_path.remove(self)
        spec = importlib.util.find_spec(name)
        if spec is None or spec.loader is None:
            return spec
        exec_module = spec.loader.exec_module

        def exec_and_patch(module):
            exec_module(module)
            try:
                _patch(module)
            except Exception as e:  # never break the build over a workaround
                sys.stderr.write(f"cm-hook: not applied ({e})\n")

        spec.loader.exec_module = exec_and_patch
        return spec


sys.meta_path.insert(0, _Finder())
