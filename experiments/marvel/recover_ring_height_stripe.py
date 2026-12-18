"""Classify owned Stage01 Level01 full collision columns for native ring queries.
This is not the actor collision bitmap. Small caller-owned summary only; no
authored map bytes, dimensions aside, are spread with the native runtime.
"""
from recover_combat import Reader,ParseError

def describe(data, first_col, last_col):
    r=Reader(data)
    r.expect("Paris.Engine.Graphics.Playfield.PlayfieldReadWriter")
    if (r.u32(),r.flag(),r.flag(),r.unpack("<h"))!=(3,False,True,3):
        raise ParseError("unsupported Stage01 Level01 playfield")
    r.expect("Paris.Engine.Graphics.Playfield.TileLayer+TileLayerReadWriter")
    if (r.str(),r.flag(),*(r.unpack("<h") for _ in range(4)))!=("Collision",True,3,0,8,8):
        raise ParseError("unsupported Stage01 explicit collision layer")
    if (r.str(),r.str(),r.flag(),r.unpack("<Q"),r.str())!=("",r"Editor\collisionkit",False,0,"Background"):
        raise ParseError("unexpected Stage01 collision layer metadata")
    w,h,encoding=r.unpack("<h"),r.unpack("<h"),r.unpack("<B")
    if (w,h,encoding)!=(702,102,0) or not (0<=first_col<=last_col<w):
        raise ParseError("unsupported collision geometry, encoding or strip")
    raw=r.take(w*h*2)
    floor_row=None
    for x in range(first_col,last_col+1):
        boundary=None
        for y in range(h):
            at=2*(y*w+x)
            tile,effect=raw[at],raw[at+1]
            if not effect and tile==4:
                if boundary is None:
                    boundary=y
            elif effect or tile!=5 or boundary is not None:
                raise ParseError(f"unsupported ring height pattern at {x},{y}")
        if not boundary:
            raise ParseError(f"ring height strip must have wall above floor at col {x}")
        if floor_row is None:
            floor_row=boundary
        elif floor_row!=boundary:
            raise ParseError(f"ring height strip has nonuniform floor at col {x}")
    return (w,h,8,first_col,last_col,floor_row)
