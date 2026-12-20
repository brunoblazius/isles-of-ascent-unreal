import bpy
for f in ['c0324', 'c0325', 'c0327', 'c0353', 'c0365', 'c0370', 'c0374', 'c0375', 't0377', 't0416', 't0417', 'tlab']:
    print('--',f)
    exec(compile(open(r'C:/Users/Bruno Blazius/Project/isles-of-ascent-unreal/blender/scripts/couro/'+f+'.py',encoding='utf-8').read(),f,'exec'),{'__name__':'x'})
