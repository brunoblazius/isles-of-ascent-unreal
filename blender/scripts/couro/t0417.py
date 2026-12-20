import bpy, numpy as np
from mathutils.kdtree import KDTree
from mathutils import Vector
X=bpy.app.driver_namespace['ioa_proj']
def apply(o,P,D,pairs):
    Ms=X['lbs'](o); Wi=np.array(o.matrix_world.inverted())
    co=np.array([tuple(v.co) for v in o.data.vertices])
    for i,j in pairs:
        t=np.append(P[i]+D[i],1.0)
        r=np.linalg.solve(Ms[i],t); loc=(Wi@r)[:3]
        dl=loc-co[i]; co[i]=loc
        if j is not None: co[j]+=dl
    o.data.vertices.foreach_set('co',co.ravel()); o.data.update()
bpy.app.driver_namespace['ioa_apply']=apply
