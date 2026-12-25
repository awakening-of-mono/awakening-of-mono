"""Awakening of Mono Colossus: mark a colossus's materials, rig and motions in Blender and import it into a mod with
tools/import_gltf.py. docs_site/docs/authoring-blender.md is its manual. It ships code only: the template, the game's
textures and anything else of the game's are made on the modder's machine from their own copy of the game."""
import os
import sys

if "bpy" in sys.modules:
    from . import gameops, jobrun, ops, props, ui

    def register():
        _deps_on_path()
        props.register()
        jobrun.register()
        ops.register()
        gameops.register()
        ui.register()

    def unregister():
        ui.unregister()
        gameops.unregister()
        ops.unregister()
        jobrun.unregister()
        props.unregister()

    def _deps_on_path():
        """The add-on's own Pillow folder (the preferences' Install Pillow) on this Blender's path too."""
        try:
            d = props.deps_dir()
        except Exception:  # noqa: BLE001 - no user folder (factory settings): nothing to add
            return
        if d and os.path.isdir(d) and d not in sys.path:
            sys.path.append(d)
