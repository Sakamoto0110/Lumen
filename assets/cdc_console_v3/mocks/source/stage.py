"""Interactive camera bookmarks for the Blender authoring scene."""
standing=newcam((.842,-2.079,1.65),(-.3,-.088,1.015),61)
bookmarks=[(1,'Seat',eye),(25,'Paired grips',pair_view),(49,'Left',port),(73,'Right',starboard),
           (97,'Standing',standing),(121,'Left grip',front_left),(145,'Right grip',front_right),
           (169,'Bridge',wide),(193,'Main',four_close),(217,'Panel',close),(241,'Scope',radar_view)]
scene.frame_start=1
scene.frame_end=264
scene.render.fps=24
scene.unit_settings.system='METRIC'
for frame,caption,cam in bookmarks:
    cam.name='View %02d | %s'%((frame-1)//24+1,caption)
    cam.data.passepartout_alpha=.97
    scene.timeline_markers.new(caption,frame=frame).camera=cam
scene.camera=eye
scene.frame_set(1)
bpy.context.view_layer.update()
for window in (() if globals().get('preserve_viewports') else bpy.context.window_manager.windows):
    for area in window.screen.areas:
        if area.type!='VIEW_3D':continue
        space=area.spaces.active
        space.camera=eye
        space.overlay.show_overlays=False
        space.show_gizmo=False
        space.show_region_ui=False
        space.show_region_toolbar=False
        space.clip_start=.008
        space.clip_end=125
        region=space.region_3d
        region.view_location=root.matrix_world@Vector((0,-.552,1.05))
        region.view_distance=1.08
        region.view_rotation=eye.matrix_world.to_quaternion()
        region.view_perspective='CAMERA'
        region.view_camera_zoom=14
        space.shading.type='MATERIAL'
        space.shading.use_scene_lights=True
        space.shading.use_scene_world=False
        space.shading.studiolight_intensity=.38
        area.tag_redraw()
bpy.ops.object.select_all(action='DESELECT')
scene.render.filepath='//review/seat.png'
