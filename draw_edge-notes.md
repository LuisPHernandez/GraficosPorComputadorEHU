# Implementing `draw_edge`

## What it needs to do

`draw_edge(object3d *optr, int ind1, int ind2, int atzeaurpegiada)` draws **one edge** of a
triangle — the segment between vertex `ind1` and vertex `ind2` — as a sequence of individual
points. This practica avoids `glBegin(GL_LINES)`; everything is drawn pixel-by-pixel via manual
interpolation, because the same technique is reused later for filling triangles and per-pixel
texturing.

The color-selection code above the `TODO` already handles:
- red for back-faces (`atzeaurpegiada` true),
- the texture color at `ind1`'s (u,v) if `optr->texturaduna`,
- the flat object color (`optr->rgb`) otherwise.

You only need to fill in the `TODO`: walk from `ind1` to `ind2` and emit one `glVertex3f` per
pixel, re-deriving the color per-pixel only when texturing (since u,v changes along the edge).

## Key facts from the codebase

- World coordinates are normalized to **[-1, 1]** (see `dibujar_triangulo`'s
  `pixeldist = 2.0/(float)dimentsioa`), and `dimentsioa` (global) is the viewport size in pixels.
  So one pixel in world units = `2.0 / dimentsioa`.
- `optr->vertex_table[i].proedcoord` is the already-projected `point3` (x,y,z) to draw.
- `optr->vertex_table[i].u` / `.v` are texture coordinates.

## Algorithm (linear interpolation along the edge)

1. Get the two endpoints:
   `p1 = vertex_table[ind1].proedcoord`, `p2 = vertex_table[ind2].proedcoord`.
2. Compute deltas: `dx = p2.x-p1.x`, `dy = p2.y-p1.y`, `dz = p2.z-p1.z`
   (and `du = u2-u1`, `dv = v2-v1` if textured).
3. Decide how many pixels to draw: take the **longest of `|dx|` or `|dy|`** (in world units) and
   divide by pixel size (`2.0/dimentsioa`) → that's your step count `lerrokop`. This is the same
   idea as a DDA line algorithm: step along the dominant axis so you don't skip or duplicate
   pixels. Clamp to at least 1 so the loop always runs.
4. Loop `i` from `0` to `lerrokop`, with `t = i/lerrokop`:
   - `x = p1.x + t*dx`, same for `y`, `z`.
   - If textured: `u = u1 + t*du`, `v = v1 + t*dv`, call `color_textura(u,v)` and
     `glColor3ub(...)` **before** each `glVertex3f` (color must be re-set per pixel here).
   - If not textured: color was already set once outside the loop — just emit the point.
   - `glVertex3f(x,y,z)`.
5. Wrap the loop in `glBegin(GL_POINTS)` / `glEnd()`.

## Sketch (pseudocode, not inserted into the file)

```c
point3 *p1ptr = &(optr->vertex_table[ind1].proedcoord);
point3 *p2ptr = &(optr->vertex_table[ind2].proedcoord);
double u1 = optr->vertex_table[ind1].u, v1 = optr->vertex_table[ind1].v;
double u2 = optr->vertex_table[ind2].u, v2 = optr->vertex_table[ind2].v;

double dx = p2ptr->x - p1ptr->x;
double dy = p2ptr->y - p1ptr->y;
double dz = p2ptr->z - p1ptr->z;
double du = u2 - u1, dv = v2 - v1;

double pixeldist = 2.0 / (double)dimentsioa;
int lerrokop = (int)(fmax(fabs(dx), fabs(dy)) / pixeldist);
if (lerrokop == 0) lerrokop = 1;

glBegin(GL_POINTS);
for (int i = 0; i <= lerrokop; i++)
    {
    double t = (double)i / (double)lerrokop;
    double x = p1ptr->x + dx*t;
    double y = p1ptr->y + dy*t;
    double z = p1ptr->z + dz*t;

    if (!atzeaurpegiada && optr->texturaduna)
        {
        double u = u1 + du*t;
        double v = v1 + dv*t;
        unsigned char *colorv = color_textura(u, v);
        glColor3ub(colorv[0], colorv[1], colorv[2]);
        }
    glVertex3f(x, y, z);
    }
glEnd();
```

## Note on wiring it up

Right now `draw_edge` is never actually reached: `dibujar_triangulo` `return`s right after drawing
the three white vertex points, before it gets to the `draw_edge(...)` calls a few lines below. To
see edges rendered you'll also need to:
1. Fill in the vertex-ordering `TODO` (`pgoiptr/perdiptr/pbeheptr`) in `dibujar_triangulo`.
2. Remove/move the early `return` so execution reaches the three `draw_edge` calls.
