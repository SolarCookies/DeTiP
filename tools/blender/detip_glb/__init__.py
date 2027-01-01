"""DeTiP model glb: imports and exports the installer's model and accessory glb files without losing anything.

See README.md in this folder for use and the design.
"""

import os

import bpy
from bpy.props import CollectionProperty, StringProperty
from bpy_extras.io_utils import ExportHelper, ImportHelper

from . import exporter
from . import glb
from . import importer


class DETIP_OT_import_glb(bpy.types.Operator, ImportHelper):
    """Import installed DeTiP model or accessory glb files with their DETIP_scenegraph data"""

    bl_idname = "import_scene.detip_glb"
    bl_label = "Import DeTiP model glb"
    bl_options = {"REGISTER", "UNDO"}

    filename_ext = ".glb"
    filter_glob: StringProperty(default="*.glb", options={"HIDDEN"})
    files: CollectionProperty(type=bpy.types.OperatorFileListElement, options={"HIDDEN", "SKIP_SAVE"})
    directory: StringProperty(subtype="DIR_PATH", options={"HIDDEN", "SKIP_SAVE"})

    def execute(self, context):
        paths = [os.path.join(self.directory, f.name) for f in self.files if f.name] or [self.filepath]
        for path in paths:
            try:
                collection = importer.import_glb(path)
            except (glb.GlbError, OSError, KeyError, ValueError) as error:
                self.report({"ERROR"}, "%s: %s" % (os.path.basename(path), error))
                return {"CANCELLED"}
            self.report({"INFO"}, "Imported %s" % collection.name)
        return {"FINISHED"}


class DETIP_OT_export_glb(bpy.types.Operator, ExportHelper):
    """Export the DeTiP model the active object belongs to as a glb"""

    bl_idname = "export_scene.detip_glb"
    bl_label = "Export DeTiP model glb"

    filename_ext = ".glb"
    filter_glob: StringProperty(default="*.glb", options={"HIDDEN"})

    @staticmethod
    def source(context):
        obj = context.active_object
        if obj is not None:
            found = exporter.detip_collection(obj)
            if found is not None:
                return found
        collection = context.collection
        return collection if collection is not None and "_detip_gltf" in collection else None

    @classmethod
    def poll(cls, context):
        return cls.source(context) is not None

    def invoke(self, context, event):
        collection = self.source(context)
        if collection is not None and not self.filepath:
            self.filepath = collection.get("detip_asset", collection.name) + self.filename_ext
        return super().invoke(context, event)

    def execute(self, context):
        collection = self.source(context)
        try:
            warnings = exporter.export_glb(collection, self.filepath)
        except (exporter.ExportError, glb.GlbError, OSError) as error:
            self.report({"ERROR"}, str(error))
            return {"CANCELLED"}
        for warning in warnings:
            self.report({"WARNING"}, warning)
        self.report({"INFO"}, "Exported %s" % os.path.basename(self.filepath))
        return {"FINISHED"}


def menu_import(self, context):
    self.layout.operator(DETIP_OT_import_glb.bl_idname, text="DeTiP model glb (.glb)")


def menu_export(self, context):
    self.layout.operator(DETIP_OT_export_glb.bl_idname, text="DeTiP model glb (.glb)")


classes = (DETIP_OT_import_glb, DETIP_OT_export_glb)


def register():
    for cls in classes:
        bpy.utils.register_class(cls)
    bpy.types.TOPBAR_MT_file_import.append(menu_import)
    bpy.types.TOPBAR_MT_file_export.append(menu_export)


def unregister():
    bpy.types.TOPBAR_MT_file_export.remove(menu_export)
    bpy.types.TOPBAR_MT_file_import.remove(menu_import)
    for cls in reversed(classes):
        bpy.utils.unregister_class(cls)
