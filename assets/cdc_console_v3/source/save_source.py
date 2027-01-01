"""Write the production scene only, keeping the user's other scenes out of the asset."""
def save_source():
    choose_state(None)
    root['kestrel_root']=True
    root.name='Kestrel | Console'
    scene.name='Lumen  |  Kestrel 06'
    scene.camera=eye
    # Pack images, including the printed instruments that were built in the cache.
    maps=set()
    for ob in scene.objects:
        for slot in ob.material_slots:
            mat=slot.material
            if mat and mat.node_tree:
                for n in mat.node_tree.nodes:
                    if n.type=='TEX_IMAGE' and n.image and n.image.source=='FILE':
                        maps.add(n.image)
    for image in maps:
        if not image.packed_file:image.pack()
    assert all(i.packed_file for i in maps)
    # Keep this portable between worktrees. Fonts remain the installed Windows fonts.
    destination=source/'kestrel.blend'
    temporary=cache/'stage.blend'
    bpy.data.libraries.write(str(temporary),{scene},fake_user=True,compress=True)
    temporary.replace(destination)
    print('Saved',destination,destination.stat().st_size,len(maps),'packed images')
    with bpy.data.libraries.load(str(destination)) as (saved,_):
        assert len(saved.scenes)==1 and scene.name in saved.scenes
        assert root.name in saved.objects and len(saved.objects)==len(scene.objects)
        print('Checked',saved.scenes,len(saved.objects),'objects')

