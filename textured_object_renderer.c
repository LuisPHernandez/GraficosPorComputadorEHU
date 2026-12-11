//	Program developed by
//	
//	Faculty of Informatics
//	University of the Basque Country
//	http://www.ehu.eus/if
//
// to compile it: gcc draw-triangles-and-objects-1+1-obj-barycentric-texture.c load-ppm.c load_obj_joseba.c -lGL -lGLU -lglut -lm
//
//  or simply:    gcc *.c -lGL -lGLU -lglut -lm
//


#include <GL/glut.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
//#include "load-triangle.h"
#include "obj.h"
#include <stdlib.h>
#include <time.h>

// texture information
// texture information

extern int load_ppm(char *file, unsigned char **buffer_ptr, int *width_ptr, int * height_ptr);
unsigned char *texture_buffer;
int texture_width,texture_height,viewport_size;

int face_index;
//triangle *triangle_ptr;
object3d *object_list_ptr;
object3d *selected_ptr;
int draw_all;
int lines_only;
int objects;
int camera;
char transformation;
int local_transformation;
int object_view;
int draw_normals;
int flatmode;
int parallel;
char file_name_buffer[100];
int draw_back_faces;
mlist *camera_mptr;
double M_cam[16];
double M_proj[16];
double proj_perspective_left, proj_perspective_right, proj_perspective_bottom, proj_perspective_top;
double proj_perspective_near, proj_perspective_far;
double proj_parallel_left, proj_parallel_right, proj_parallel_bottom, proj_parallel_top;
double proj_parallel_near, proj_parallel_far;
color3 Ia;
#define MAX_MATERIALS 32
material material_table[MAX_MATERIALS];   // materials read from materials.txt
int num_materials;                        // how many of them were read
#define NUM_LIGHTS 4
light lights[NUM_LIGHTS];   // 0: sun, 1: bulb, 2: the object's spotlight, 3: the camera's spotlight
double att_a0 = 1.0, att_a1 = 0.2, att_a2 = 0.1;    // attenuation of the lights with a position: f(d) = min(1, 1 / (a0 + a1·d + a2·d²))
double spot_exponent = 10.0;   // Warn model

// Multiply matrices m1 and m2 and store the product in matrix m. 
void mxm(double *m, double *m1, double *m2)
{
    int i, j, k;

    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++)
            {
            m[i*4+j] = 0.0;
            for (k = 0; k < 4; k++)
                m[i*4+j] += m1[i*4+k] * m2[k*4+j];
            }
}


void apply_transformation_to_camera_left(double m[16])
{
    mlist *new_ptr;

    new_ptr = (mlist *)malloc(sizeof(mlist));
    mxm(new_ptr->m, m, camera_mptr->m); // T · M (world axes)
    new_ptr->hptr = camera_mptr;
    camera_mptr = new_ptr;
}

void apply_transformation_to_camera_right(double m[16])
{
    mlist *new_ptr;

    new_ptr = (mlist *)malloc(sizeof(mlist));
    mxm(new_ptr->m, camera_mptr->m, m); // M · T (camera's own axes)
    new_ptr->hptr = camera_mptr;
    camera_mptr = new_ptr;
}


void apply_transformation_to_object_left(double m[16])
{
    mlist *new_ptr;

    if (selected_ptr == 0) return;
    new_ptr = (mlist *)malloc(sizeof(mlist));
    mxm(new_ptr->m, m, selected_ptr->mptr->m); // T · M (global)
    new_ptr->hptr = selected_ptr->mptr;
    selected_ptr->mptr = new_ptr;
}

void apply_transformation_to_object_right(double m[16])
{
    mlist *new_ptr;

    if (selected_ptr == 0) return;
    new_ptr = (mlist *)malloc(sizeof(mlist));
    mxm(new_ptr->m, selected_ptr->mptr->m, m); // M · T (local)
    new_ptr->hptr = selected_ptr->mptr;
    selected_ptr->mptr = new_ptr;
}

unsigned char *texture_color(float u, float v)
{
    int column;
    int row;
    size_t offset;

    /*
     * Convert normalized texture coordinates into discrete PPM coordinates.
     *
     * u = 0.0 is the left side.
     * u = 1.0 is the right side.
     *
     * v = 0.0 is the bottom in OpenGL, but PPM row 0 is the top,
     * so the vertical coordinate must be inverted.
     */
    column = (int)(u * texture_width);
    row = (int)((1.0f - v) * texture_height);

    /*
     * Protect against rounding at the image boundaries.
     * Valid columns are 0 through texture_width - 1.
     * Valid rows are 0 through texture_height - 1.
     */
    if (column < 0)
        column = 0;
    else if (column >= texture_width)
        column = texture_width - 1;

    if (row < 0)
        row = 0;
    else if (row >= texture_height)
        row = texture_height - 1;

    /*
     * Convert the two-dimensional PPM position into a one-dimensional
     * pixel number:
     *
     *     pixel number = row * row width + column
     *
     * Each P6 pixel occupies three bytes: red, green and blue.
     */
    offset = 3 * ((size_t)row * texture_width + column);

    return texture_buffer + offset;
}

void print_matrix16(double *m)
{
int i;

for (i = 0;i<4;i++)
   printf("%lf, %lf, %lf, %lf\n",m[i*4],m[i*4+1],m[i*4+2], m[i*4+3]);
}


// Multiply vector v by matrix m and store it in the vector indicated by the res pointer. 
// It assumes that the fourth component of vector v and result res is 0.
void mxv(double *res, double *m, double *v)
{
    res[0] = m[0]*v[0] + m[1]*v[1] + m[2]*v[2];
    res[1] = m[4]*v[0] + m[5]*v[1] + m[6]*v[2];
    res[2] = m[8]*v[0] + m[9]*v[1] + m[10]*v[2];
}


// Multiply point p by matrix m and store it in the point indicated by pptr. 
// It assumes that the fourth component of point p is 1.
// If the result's fourth component w is not 1, according to the matrix's fourth row, return its equivalent: x/w, y/w and z/w.
void mxp(point3 *pptr, double m[16], point3 p)
{
    double w;

    pptr->x = m[0]*p.x + m[1]*p.y + m[2]*p.z + m[3];
    pptr->y = m[4]*p.x + m[5]*p.y + m[6]*p.z + m[7];
    pptr->z = m[8]*p.x + m[9]*p.y + m[10]*p.z + m[11];
    w = m[12]*p.x + m[13]*p.y + m[14]*p.z + m[15];

    if (w != 1.0 && w != 0.0)
    {
        pptr->x /= w;
        pptr->y /= w;
        pptr->z /= w;
    }
}

// Build in m the camera to world matrix of a camera placed at E,
// looking at at, with up as the vertical hint.
void look_at(double m[16], double E[3], double at[3], double up[3])
{
    double Xc[3], Yc[3], Zc[3], len;
    int i;

    // Zc = (E - at) / |E - at|
    for (i = 0; i < 3; i++) Zc[i] = E[i] - at[i];
    len = sqrt(Zc[0]*Zc[0] + Zc[1]*Zc[1] + Zc[2]*Zc[2]);
    for (i = 0; i < 3; i++) Zc[i] /= len;

    // Xc = (up x Zc) / |up x Zc|
    Xc[0] = up[1]*Zc[2] - up[2]*Zc[1];
    Xc[1] = up[2]*Zc[0] - up[0]*Zc[2];
    Xc[2] = up[0]*Zc[1] - up[1]*Zc[0];
    len = sqrt(Xc[0]*Xc[0] + Xc[1]*Xc[1] + Xc[2]*Xc[2]);
    for (i = 0; i < 3; i++) Xc[i] /= len;

    // Yc = Zc x Xc
    Yc[0] = Zc[1]*Xc[2] - Zc[2]*Xc[1];
    Yc[1] = Zc[2]*Xc[0] - Zc[0]*Xc[2];
    Yc[2] = Zc[0]*Xc[1] - Zc[1]*Xc[0];

    // save the axes and the position
    for (i = 0; i < 3; i++)
        {
        m[i*4+0] = Xc[i];
        m[i*4+1] = Yc[i];
        m[i*4+2] = Zc[i];
        m[i*4+3] = E[i];
        }
    m[12] = 0.0; m[13] = 0.0; m[14] = 0.0; m[15] = 1.0;
}

// Build M_cam (reference system change) from the matrix at the head of camera_mptr,
// or from the selected object's matrix when we are in the object view.
// The axes go from the columns to the rows, and the last column is -axis·E.
void compute_camera_matrix()
{
    int i;
    double c[16];

    if (object_view == 1 && selected_ptr != 0)
        {
        // the airplane's nose points to its +z, but a camera looks to its -z:
        for (i = 0; i < 16; i++) c[i] = selected_ptr->mptr->m[i];
        c[0] = -c[0]; c[4] = -c[4]; c[8]  = -c[8];
        c[2] = -c[2]; c[6] = -c[6]; c[10] = -c[10];
        }
    else
        for (i = 0; i < 16; i++) c[i] = camera_mptr->m[i];

    for (i = 0; i < 3; i++)
        {
        M_cam[i*4+0] = c[0*4+i];
        M_cam[i*4+1] = c[1*4+i];
        M_cam[i*4+2] = c[2*4+i];
        M_cam[i*4+3] = -(c[0*4+i]*c[3] + c[1*4+i]*c[7] + c[2*4+i]*c[11]);
        }
    M_cam[12] = 0.0; M_cam[13] = 0.0; M_cam[14] = 0.0; M_cam[15] = 1.0;
}

void compute_parallel_projection_matrix()
{
    int i;

    for (i = 0; i < 16; i++) M_proj[i] = 0.0;
    
    M_proj[0] = 2 / (proj_parallel_right - proj_parallel_left);
    M_proj[5] = 2 / (proj_parallel_top - proj_parallel_bottom);
    M_proj[10] = 2 / (proj_parallel_far - proj_parallel_near);
    M_proj[3] = - (proj_parallel_right + proj_parallel_left) / (proj_parallel_right - proj_parallel_left);
    M_proj[7] = - (proj_parallel_top + proj_parallel_bottom) / (proj_parallel_top - proj_parallel_bottom);
    M_proj[11] = (proj_parallel_far + proj_parallel_near) / (proj_parallel_far - proj_parallel_near);
    M_proj[15] = 1.0;
}

void compute_perspective_projection_matrix()
{
    int i;

    for (i = 0; i < 16; i++) M_proj[i] = 0.0;
    
    M_proj[0] = (2 * proj_perspective_near) / (proj_perspective_right - proj_perspective_left);
    M_proj[2] = (proj_perspective_right + proj_perspective_left) / (proj_perspective_right - proj_perspective_left);
    M_proj[5] = (2 * proj_perspective_near) / (proj_perspective_top - proj_perspective_bottom);
    M_proj[6] = (proj_perspective_top + proj_perspective_bottom) / (proj_perspective_top - proj_perspective_bottom);
    M_proj[10] = (proj_perspective_far + proj_perspective_near) / (proj_perspective_far - proj_perspective_near);
    M_proj[11] = 2*(proj_perspective_far * proj_perspective_near) / (proj_perspective_far - proj_perspective_near);
    M_proj[14] = -1;
}

// Obtain the coordinates of the object's vertices and normal vectors in the camera reference system,
// and project the vertices
void obtain_camera_view(object3d *optr)
{
    int i;
    double M[16];

    // M = M_cam · M_obj
    mxm(M, M_cam, optr->mptr->m);

    // each vertex: its point in camera coordinates, projected, and its normal in camera coordinates
    for (i = 0; i<optr->num_vertices; i++) 
        { 
            // get viewer coordinates
            mxp(&(optr->vertex_table[i].camcoord), M, optr->vertex_table[i].coord);

            // Get projected coordinates
            mxp(&(optr->vertex_table[i].proedcoord), M_proj, optr->vertex_table[i].camcoord);

            // get normal vector in camera coordinates
            mxv(optr->vertex_table[i].Ncam, M, optr->vertex_table[i].N);
        }
        
    // get the face normal in the viewer coordinate system 
    for (i = 0; i<optr->num_faces; i++) 
        {
            mxv(optr->face_table[i].Ncam, M, optr->face_table[i].N);
        }
}



void obtain_modelview(double *m1, double *m2)
{
}

void obtain_table(double* M) 
{
}

// Compute the colour seen at point p (in camera coordinates) with normal N,
// from the object's material and the lights.
void light_point(object3d *optr, point3 *p, double *N, unsigned char *colour)
{
    double r, g, b, sr, sg, sb;
    double NL, NH, len, vlen, hlen, s, d, att;
    double L[3], V[3], H[3];
    double cone;
    int i;

    // ambient light: I = Ka · Ia, for each colour channel
    r = optr->ka.r * Ia.r;
    g = optr->ka.g * Ia.g;
    b = optr->ka.b * Ia.b;
    sr = 0.0; sg = 0.0; sb = 0.0;

    // the normal's length is 1 unless the object was scaled
    len = sqrt(N[0]*N[0] + N[1]*N[1] + N[2]*N[2]);
    if (len == 0.0) len = 1.0;

    // V: from the point towards the camera, which is at the origin
    if (parallel == 1)
        {
        V[0] = 0.0; V[1] = 0.0; V[2] = 1.0;
        }
    else
        {
        V[0] = -p->x; V[1] = -p->y; V[2] = -p->z;
        vlen = sqrt(V[0]*V[0] + V[1]*V[1] + V[2]*V[2]);
        if (vlen > 0.0) { V[0] /= vlen; V[1] /= vlen; V[2] /= vlen; }
        }

    // each light that is on: Kd · Il · (N · L)
    for (i = 0; i < NUM_LIGHTS; i++)
        {
        if (lights[i].onoff == 0) continue;

        att = 1.0;  // only lights with position are attenuated

        if (lights[i].type == 0)   // sun: L is the same for every point, opposite to where the light travels
            {
                L[0] = -lights[i].camdir[0];
                L[1] = -lights[i].camdir[1];
                L[2] = -lights[i].camdir[2];
            }
        
        else if (lights[i].type == 1 || lights[i].type == 2)   // bulb: L goes from this point to the bulb
            {
                L[0] = lights[i].campos[0] - p->x;
                L[1] = lights[i].campos[1] - p->y;
                L[2] = lights[i].campos[2] - p->z;
                d = sqrt(L[0]*L[0] + L[1]*L[1] + L[2]*L[2]);   // distance from the point to the bulb
                if (d == 0.0) continue;                        // the bulb is exactly on the point
                L[0] /= d; L[1] /= d; L[2] /= d;

                // attenuation: the farther the bulb, the less light it gives
                att = 1.0 / (att_a0 + att_a1*d + att_a2*d*d);
                if (att > 1.0) att = 1.0;

                if (lights[i].type == 2)   // spotlight: only the points inside its cone get light
                {
                    // cosine of the angle between the cone's axis F and the ray from the light to the point, -L
                    cone = -(L[0]*lights[i].camdir[0] + L[1]*lights[i].camdir[1] + L[2]*lights[i].camdir[2]);
                    if (cone < lights[i].aperture) continue;   // outside the cone
                    att *= pow(cone, spot_exponent);           // weaker towards the edge of the cone
                }
            }
        else continue;

        NL = (N[0]*L[0] + N[1]*L[1] + N[2]*L[2]) / len;
        if (NL <= 0.0) continue;   // the light doesn't reach this point

        // diffuse: Kd · Il · (N · L)
        r += att * optr->kd.r * lights[i].I.r * NL;
        g += att * optr->kd.g * lights[i].I.g * NL;
        b += att * optr->kd.b * lights[i].I.b * NL;

        // specular: Ks · Il · (N · H)^ns
        H[0] = L[0] + V[0]; H[1] = L[1] + V[1]; H[2] = L[2] + V[2];
        hlen = sqrt(H[0]*H[0] + H[1]*H[1] + H[2]*H[2]);
        if (hlen == 0.0) continue;
        NH = (N[0]*H[0] + N[1]*H[1] + N[2]*H[2]) / (len * hlen);
        if (NH > 0.0)
            {
            s = pow(NH, optr->ns);
            sr += att * optr->ks.r * lights[i].I.r * s;
            sg += att * optr->ks.g * lights[i].I.g * s;
            sb += att * optr->ks.b * lights[i].I.b * s;
            }
        }

    // ambient and diffuse take the object's colour, the highlight keeps the colour of ks and the light
    r = r * optr->rgb.r + sr * 255.0;
    g = g * optr->rgb.g + sg * 255.0;
    b = b * optr->rgb.b + sb * 255.0;

    // with several lights the sum can go over 255
    if (r > 255.0) r = 255.0;
    if (g > 255.0) g = 255.0;
    if (b > 255.0) b = 255.0;

    colour[0] = (unsigned char) r;
    colour[1] = (unsigned char) g;
    colour[2] = (unsigned char) b;
}

// Light face ti. In flat mode (flatmode == 1) the whole face gets a single colour,
// computed with its normal at its first vertex. In smooth mode each vertex gets its own colour,
// computed with its own normal, and the colours are interpolated when the face is drawn.
void calculate_lighting(object3d *optr, int ti)
{
    int k, ind;

    if (flatmode == 1)
        {
        ind = optr->face_table[ti].vertex_ind_table[0];
        light_point(optr, &(optr->vertex_table[ind].camcoord),
                    optr->face_table[ti].Ncam, optr->face_table[ti].rgb);
        }
    else
        {
        for (k = 0; k < optr->face_table[ti].num_vertices; k++)
            {
            ind = optr->face_table[ti].vertex_ind_table[k];
            light_point(optr, &(optr->vertex_table[ind].camcoord),
                        optr->vertex_table[ind].Ncam, optr->vertex_table[ind].rgb);
            }
        }
}

void draw_edge(object3d *optr, int ind1, int ind2, int is_back_face, unsigned char *colour)
{
    unsigned char *colorv;
    unsigned char *c1, *c2;
    point3 *p1ptr, *p2ptr;
    double u1, v1, u2, v2;
    double dx, dy, dz, du, dv;
    double pixel_distance;
    double t, x, y, z, u, v;
    int step_count, i;

    // backfaces are drawn in red 
    // the color for an object without texture is in optr->rgb
    // if the object has texture each pixel must compute the colour: call to texture_color(u,v) to get it!
    if(is_back_face)
        {  // we know that back-faces must be drawn in red, because if draw_back_faces is 0, 
        // the function draw_polygon finishes without drawing anything. And so, it does not call to 
        // draw_triangle  which calls to draw_edge(). So we are here because back-faces must be drawn in red.
        glColor3ub(255,0,0); // red
        }
    else
        { 
        // if the object does not have texture, then the colour to be used is the colour of the object
        if (optr->has_texture) 
            {
            // get the colour corresponding to (u,v) coordinates of the first point
            // we will use these coordinates to catch its colour in the texture.
            colorv = texture_color(optr->vertex_table[ind1].u, optr->vertex_table[ind1].v);
            // set the colour to be used to draw next pixel(s)
            glColor3ub(colorv[0],colorv[1],colorv[2]);
            }
        else
            {  
            // if the object does not have any texture use the colour of the object (already affected by the lights).          
            glColor3ub(colour[0], colour[1], colour[2]);
            }
        }

    // grab the two endpoints (already-projected coordinates) and their texture coords
    p1ptr = &(optr->vertex_table[ind1].proedcoord);
    p2ptr = &(optr->vertex_table[ind2].proedcoord);
    u1 = optr->vertex_table[ind1].u;  v1 = optr->vertex_table[ind1].v;
    u2 = optr->vertex_table[ind2].u;  v2 = optr->vertex_table[ind2].v;

    dx = p2ptr->x - p1ptr->x;
    dy = p2ptr->y - p1ptr->y;
    dz = p2ptr->z - p1ptr->z;
    du = u2 - u1;
    dv = v2 - v1;

    // distance of the larger axis span
    pixel_distance = 2.0 / (double)viewport_size;
    step_count = (int)(fmax(fabs(dx), fabs(dy)) / pixel_distance);
    if (step_count == 0) step_count = 1;

    glBegin(GL_POINTS);
    for (i = 0; i <= step_count; i++)
        {
        t = (double)i / (double)step_count;
        x = p1ptr->x + t*dx;
        y = p1ptr->y + t*dy;
        z = p1ptr->z + t*dz;

        if ((!is_back_face) && optr->has_texture)
            {
            u = u1 + t*du;
            v = v1 + t*dv;
            colorv = texture_color(u, v);
            glColor3ub(colorv[0], colorv[1], colorv[2]);
            }
        else if ((!is_back_face) && flatmode == 0)
            {
            // smooth: mix the two ends' colours according to how far along the edge we are
            c1 = optr->vertex_table[ind1].rgb;
            c2 = optr->vertex_table[ind2].rgb;
            glColor3ub((unsigned char)((1.0 - t)*c1[0] + t*c2[0]),
                       (unsigned char)((1.0 - t)*c1[1] + t*c2[1]),
                       (unsigned char)((1.0 - t)*c1[2] + t*c2[2]));
            }
        glVertex3f((float)x, (float)y, (float)z);
        }
    glEnd();
}

// Given an edge from vertex ind_a to vertex ind_b, find the point on that
// edge at height y_target. Writes the result into *x_out, *z_out, *u_out, *v_out
void point_on_edge_at_y(object3d *optr, int ind_a, int ind_b, double y_target,
                         double *x_out, double *z_out, double *u_out, double *v_out)
{
    point3 *pa = &(optr->vertex_table[ind_a].proedcoord);
    point3 *pb = &(optr->vertex_table[ind_b].proedcoord);
    double ua = optr->vertex_table[ind_a].u, va = optr->vertex_table[ind_a].v;
    double ub = optr->vertex_table[ind_b].u, vb = optr->vertex_table[ind_b].v;
    double t;

    t = (y_target - pa->y) / (pb->y - pa->y);

    *x_out = pa->x + t * (pb->x - pa->x);
    *z_out = pa->z + t * (pb->z - pa->z);
    *u_out = ua + t * (ub - ua);
    *v_out = va + t * (vb - va);
}

// Draws one row of the triangle at fixed height y, between two given
// edge points. Steps along x in pixel_distance increments.
void fill_horizontal_segment(object3d *optr, double y,
                            double xa, double za, double ua, double va,
                            double xb, double zb, double ub, double vb,
                            int is_back_face)
{
    double x_left, z_left, u_left, v_left;
    double x_right, z_right, u_right, v_right;
    double pixel_distance, s, x, z, u, v;
    unsigned char *colorv;
    int step_count, i;

    // order the two edge points left-to-right
    if (xa <= xb)
        {
        x_left = xa; z_left = za; u_left = ua; v_left = va;
        x_right = xb; z_right = zb; u_right = ub; v_right = vb;
        }
    else
        {
        x_left = xb; z_left = zb; u_left = ub; v_left = vb;
        x_right = xa; z_right = za; u_right = ua; v_right = va;
        }

    pixel_distance = 2.0 / (double)viewport_size;
    step_count = (int)(fabs(x_right - x_left) / pixel_distance);
    if (step_count == 0) step_count = 1;

    // non-textured color is fixed for the whole row, textured color is
    // recomputed per-pixel inside the loop below
    if (is_back_face)
        {
        glColor3ub(255,0,0);
        }
    else if (!optr->has_texture)
        {
        glColor3ub(optr->rgb.r, optr->rgb.g, optr->rgb.b);
        }

    glBegin(GL_POINTS);
    for (i = 0; i <= step_count; i++)
        {
        s = (double)i / (double)step_count;
        x = x_left + s * (x_right - x_left);
        z = z_left + s * (z_right - z_left);

        if ((!is_back_face) && optr->has_texture)
            {
            u = u_left + s * (u_right - u_left);
            v = v_left + s * (v_right - v_left);
            colorv = texture_color(u, v);
            glColor3ub(colorv[0], colorv[1], colorv[2]);
            }
        glVertex3f((float)x, (float)y, (float)z);
        }
    glEnd();
}

// Fills all horizontal lines between y_start and y_end, where each line's 
// two boundary points come from edge a (edge_a1,edge_a2)
// and edge b (edge_b1,edge_b2). Used once per triangle half.
void fill_triangle_region(object3d *optr,
                           int edge_a1, int edge_a2,
                           int edge_b1, int edge_b2,
                           double y_start, double y_end,
                           int is_back_face)
{
    double pixel_distance, y;
    double xa, za, ua, va;
    double xb, zb, ub, vb;
    int step_count, i;

    if (y_start == y_end) return;

    pixel_distance = 2.0 / (double)viewport_size;
    step_count = (int)(fabs(y_start - y_end) / pixel_distance);
    if (step_count == 0) step_count = 1;

    for (i = 0; i <= step_count; i++)
        {
        y = y_start + (y_end - y_start) * ((double)i / (double)step_count);

        point_on_edge_at_y(optr, edge_a1, edge_a2, y, &xa, &za, &ua, &va);
        point_on_edge_at_y(optr, edge_b1, edge_b2, y, &xb, &zb, &ub, &vb);

        fill_horizontal_segment(optr, y, xa, za, ua, va, xb, zb, ub, vb, is_back_face);
        }
}

// Computes the barycentric weights (alpha, beta, gamma) of point (px,py)
// with respect to triangle (ax,ay),(bx,by),(cx,cy).
int barycentric_weights(double px, double py,
                        double ax, double ay,
                        double bx, double by,
                        double cx, double cy,
                        double *alpha, double *beta, double *gamma)
{
    double denom = (ax - cx) * (by - cy) - (bx - cx) * (ay - cy);

    if (denom == 0.0) return 0;

    *alpha = ((px - cx) * (by - cy) - (bx - cx) * (py - cy)) / denom;
    *beta = ((ax - cx) * (py - cy) - (px - cx) * (ay - cy)) / denom;
    *gamma = 1.0 - *alpha - *beta;

    return 1;
}

// Mix three colour values with barycentric weights, keeping the result between 0 and 255
// (for points on the triangle's border the weights can fall slightly outside [0, 1])
unsigned char mix3(double alpha, unsigned char c0, double beta, unsigned char c1,
                   double gamma, unsigned char c2)
{
    double c = alpha*c0 + beta*c1 + gamma*c2;

    if (c < 0.0) c = 0.0;
    if (c > 255.0) c = 255.0;
    return (unsigned char) c;
}

// Draws one row at a height y.
// For each pixel, computes barycentric weights against the triangle's
// three vertices and uses them to get z, u, v.
void fill_horizontal_segment_barycentric(object3d *optr, double y, double xa, double xb,
                                          int ind0, int ind1, int ind2, int is_back_face,
                                          unsigned char *colour)
{
    point3 *p0ptr, *p1ptr, *p2ptr;
    double u0, v0, u1, v1, u2, v2;
    double alpha, beta, gamma;
    double x_left, x_right, pixel_distance, x, z, u, v;
    unsigned char *colorv;
    unsigned char *c0, *c1, *c2;
    int step_count, i;

    p0ptr = &(optr->vertex_table[ind0].proedcoord);
    p1ptr = &(optr->vertex_table[ind1].proedcoord);
    p2ptr = &(optr->vertex_table[ind2].proedcoord);
    u0 = optr->vertex_table[ind0].u;  v0 = optr->vertex_table[ind0].v;
    u1 = optr->vertex_table[ind1].u;  v1 = optr->vertex_table[ind1].v;
    u2 = optr->vertex_table[ind2].u;  v2 = optr->vertex_table[ind2].v;

    x_left  = (xa <= xb) ? xa : xb;
    x_right = (xa <= xb) ? xb : xa;

    pixel_distance = 2.0 / (double)viewport_size;
    step_count = (int)ceil(fabs(x_right - x_left) / pixel_distance);
    if (step_count == 0) step_count = 1;

    if (is_back_face)
        {
        glColor3ub(255,0,0);
        }
    else if (!optr->has_texture)
        {
            glColor3ub(colour[0], colour[1], colour[2]);
        }

    glBegin(GL_POINTS);
    for (i = 0; i <= step_count; i++)
        {
        x = x_left + (x_right - x_left) * ((double)i / (double)step_count);

        barycentric_weights(x, y, p0ptr->x, p0ptr->y, p1ptr->x, p1ptr->y,
                            p2ptr->x, p2ptr->y, &alpha, &beta, &gamma);

        z = alpha*p0ptr->z + beta*p1ptr->z + gamma*p2ptr->z;

        if ((!is_back_face) && optr->has_texture)
            {
                u = alpha*u0 + beta*u1 + gamma*u2;
                v = alpha*v0 + beta*v1 + gamma*v2;
                colorv = texture_color(u, v);
                glColor3ub(colorv[0], colorv[1], colorv[2]);
            }
        else if ((!is_back_face) && flatmode == 0)
            {
                // smooth: mix the three vertices' colours with the same weights as z
                c0 = optr->vertex_table[ind0].rgb;
                c1 = optr->vertex_table[ind1].rgb;
                c2 = optr->vertex_table[ind2].rgb;
                glColor3ub(mix3(alpha, c0[0], beta, c1[0], gamma, c2[0]),
                        mix3(alpha, c0[1], beta, c1[1], gamma, c2[1]),
                        mix3(alpha, c0[2], beta, c1[2], gamma, c2[2]));
            }
            glVertex3f((float)x, (float)y, (float)z);
        }
    glEnd();
}

// Fills the interior of a triangle using scanlines.
void fill_triangle_region_barycentric(object3d *optr,
                                       int edge_a1, int edge_a2,
                                       int edge_b1, int edge_b2,
                                       int ind0, int ind1, int ind2,
                                       double y_start, double y_end,
                                       int is_back_face, unsigned char *colour)
{
    double y;
    double xa, za, ua, va;
    double xb, zb, ub, vb;
    double pixel_distance;
    int step_count, i;

    if (y_start == y_end) return;

    pixel_distance = 2.0 / (double)viewport_size;
    step_count = (int)ceil(fabs(y_start - y_end) / pixel_distance);
    if (step_count == 0) step_count = 1;

    for (i = 0; i <= step_count; i++)
        {
        y = y_start + (y_end - y_start) * ((double)i / (double)step_count);

        point_on_edge_at_y(optr, edge_a1, edge_a2, y, &xa, &za, &ua, &va);
        point_on_edge_at_y(optr, edge_b1, edge_b2, y, &xb, &zb, &ub, &vb);

        fill_horizontal_segment_barycentric(optr, y, xa, xb, ind0, ind1, ind2, is_back_face, colour);
        }
}

/* fidx is the face index
** i1 if the face has more than 3 vertices there will be more than 1 triangle, 
** i1 indicates the ith triangle of the face:
**  a.- The first vertex and the next two vertices form the first triangle, so
        0, 1, 2 are the indices of the vertices and i1 will be 1
    b.- the first vertex and the third and fourth vertices form the next triangle. So
        0, 2, 3 are the indices and consequently 1i will be 2 (second triangle of the 
        face)
    c.- 0, 3, 4 form the next triangle and so i1= 3...
** is_back_face indicates that the face is a backface. Depending of the state of the application tha face will be drawn in red or it will not be drawn
*/
void draw_triangle(object3d *optr, int fidx, int i1, int is_back_face)
{
    point3 *top_point_ptr, *bottom_point_ptr, *middle_point_ptr;
    float x, y, z, u, v, nx, ny;
    float length, l12, l23, l13, d1v23, d2v13, d3v12;
    float line_interval,pixel_distance;
    float alpha, beta, gamma;
    float top_effect, bottom_effect, middle_effect;
    float *long_ptr,*medium_ptr, *short_ptr;
    float  long_length, parallel_length;
    int parallel_count_along_long, inner_count;
    int line_count,i,j;
    int ind0, ind1, ind2, top_index, middle_index, bottom_index;
    point3 *p1ptr, *p2ptr, *p3ptr;
    double *camera_normal;
    double transformation,second_transformation;
    float x1,x2, y1;
    unsigned char *colour = optr->face_table[fidx].rgb;


    // obtain the triangle's three vertices
    ind0 = optr->face_table[fidx].vertex_ind_table[0];
    ind1 = optr->face_table[fidx].vertex_ind_table[i1];
    ind2 = optr->face_table[fidx].vertex_ind_table[i1+1];


    p1ptr = &(optr->vertex_table[ind0].proedcoord);
    p2ptr = &(optr->vertex_table[ind1].proedcoord);
    p3ptr = &(optr->vertex_table[ind2].proedcoord);
        
    // I will draw everything point by point!!     
    // first I will calculate what the distance between two pixels is in our world (the world between -1 and 1)       
    pixel_distance = 2.0/(float)viewport_size;

    int vert_idx[3] = { ind0, ind1, ind2 };
    double ys[3] = {
        optr->vertex_table[ind0].proedcoord.y,
        optr->vertex_table[ind1].proedcoord.y,
        optr->vertex_table[ind2].proedcoord.y
        };
    int tmp;

    // sort indexes by y, [0] = top, [1] = middle, [2] = bottom
    if (ys[0] < ys[1]) {
        double ty = ys[0]; ys[0] = ys[1]; ys[1] = ty;
        tmp = vert_idx[0]; vert_idx[0] = vert_idx[1]; vert_idx[1] = tmp;
    }
    if (ys[1] < ys[2]) {
        double ty = ys[1]; ys[1] = ys[2]; ys[2] = ty;
        tmp = vert_idx[1]; vert_idx[1] = vert_idx[2]; vert_idx[2] = tmp;
    }
    if (ys[0] < ys[1]) {
        double ty = ys[0]; ys[0] = ys[1]; ys[1] = ty;
        tmp = vert_idx[0]; vert_idx[0] = vert_idx[1]; vert_idx[1] = tmp;
    }

    top_index    = vert_idx[0];
    middle_index = vert_idx[1];
    bottom_index = vert_idx[2];

    top_point_ptr    = &(optr->vertex_table[top_index].proedcoord);
    middle_point_ptr = &(optr->vertex_table[middle_index].proedcoord);
    bottom_point_ptr = &(optr->vertex_table[bottom_index].proedcoord);
            
            // edge 1-2
        draw_edge(optr,top_index,bottom_index, is_back_face, colour);
            // edge 1-3
        draw_edge(optr,top_index,middle_index, is_back_face, colour);
            // edge 2-3
        draw_edge(optr,middle_index,bottom_index, is_back_face, colour);
    // if the user wants only the limits of the triangles (only edges) the work is done.
    if (lines_only == 1 || is_back_face) return; 
        
    // In other case the triangle must be filled, fill the triangle drawing 
    // horizontal segments

    // upper region, top->middle edge and top->bottom edge
    // fill_triangle_region(optr, top_index, middle_index, top_index, bottom_index,
    //                    top_point_ptr->y, middle_point_ptr->y, is_back_face);

    fill_triangle_region_barycentric(optr, top_index, middle_index, top_index, bottom_index,
                                  top_index, middle_index, bottom_index,
                                  top_point_ptr->y, middle_point_ptr->y, is_back_face, colour);

    // lower region, middle->bottom edge and top->bottom edge
    // fill_triangle_region(optr, middle_index, bottom_index, top_index, bottom_index,
    //                    middle_point_ptr->y, bottom_point_ptr->y, is_back_face);

    
    fill_triangle_region_barycentric(optr, middle_index, bottom_index, top_index, bottom_index,
                                  top_index, middle_index, bottom_index,
                                  middle_point_ptr->y, bottom_point_ptr->y, is_back_face, colour);

    return;
}

// Draw the normal of a face from its center.
// Both ends are computed in camera coordinates.
void draw_face_normal(object3d *optr, int ti)
{
    int i, n, ind;
    double k = 0.1; // length of the spike
    double *N = optr->face_table[ti].Ncam;
    point3 start, end, pstart, pend;

    // start: the center of the face, the average of its vertices
    n = optr->face_table[ti].num_vertices;
    start.x = 0.0; start.y = 0.0; start.z = 0.0;
    for (i = 0; i < n; i++)
        {
        ind = optr->face_table[ti].vertex_ind_table[i];
        start.x += optr->vertex_table[ind].camcoord.x;
        start.y += optr->vertex_table[ind].camcoord.y;
        start.z += optr->vertex_table[ind].camcoord.z;
        }
    start.x /= n; start.y /= n; start.z /= n;

    // end: move k units from the center along the normal
    end.x = start.x + k*N[0];
    end.y = start.y + k*N[1];
    end.z = start.z + k*N[2];

    // project both ends
    mxp(&pstart, M_proj, start);
    mxp(&pend, M_proj, end);

    // OpenGL draws the segment between them
    glColor3ub(255, 255, 0); // yellow
    glBegin(GL_LINES);
    glVertex3f(pstart.x, pstart.y, pstart.z);
    glVertex3f(pend.x, pend.y, pend.z);
    glEnd();
}

void draw_polygon(object3d *optr, int ti)
{
    int i, ind0, ind1, ind2, ind, n;
    point3 *p;
    int is_back_face, above, below, left, right, too_close, too_far;
    double * camera_normal;
    double D, top_limit, bottom_limit, right_limit, left_limit, near_limit, far_limit;

    if (ti >= optr->num_faces) return;
    // I will calculate visibility using the first three vertices.
    ind0 = optr->face_table[ti].vertex_ind_table[0];
    ind1 = optr->face_table[ti].vertex_ind_table[1];
    ind2 = optr->face_table[ti].vertex_ind_table[2];

    // decide whether it should be drawn: do not draw those outside the viewing volume
    above = 0; below = 0; right = 0; left = 0; too_far = 0; too_close = 0;
    n = optr->face_table[ti].num_vertices;
    for (i = 0; i < n; i++)
    {
        ind = optr->face_table[ti].vertex_ind_table[i];
        p = &(optr->vertex_table[ind].camcoord);          // a vertex in camera coordinates
        D = -(p->z);

        if (parallel == 1)
        {
            top_limit = proj_parallel_top; bottom_limit = proj_parallel_bottom;
            right_limit = proj_parallel_right; left_limit = proj_parallel_left;
            near_limit = proj_parallel_near; far_limit = proj_parallel_far;
        } else
        {
            top_limit = (D*proj_perspective_top)/proj_perspective_near;
            bottom_limit = (D*proj_perspective_bottom)/proj_perspective_near;
            left_limit = (D*proj_perspective_left)/proj_perspective_near;
            right_limit = (D*proj_perspective_right)/proj_perspective_near;
            near_limit = proj_perspective_near; far_limit = proj_perspective_far;

            // a vertex closer than the near plane breaks the division by w
            if (D < near_limit) return;
        }

        if (D > far_limit) ++too_far;
        if (D < near_limit) ++too_close;
        if (p->y > top_limit) ++above;
        if (p->y < bottom_limit) ++below;
        if (p->x > right_limit) ++right;
        if (p->x < left_limit) ++left;
    }

    if (above == n || below == n || left == n || right == n || too_close == n || too_far == n) return;

    // back face test in camera coordinates, the face is visible if Ncam · V > 0,
    // where V goes from the face towards the observer
    camera_normal = optr->face_table[ti].Ncam;
    if (parallel == 1) { 
        is_back_face = (camera_normal[2] < 0.0);
    }
    else {
        point3 *p = &(optr->vertex_table[ind0].camcoord);
        is_back_face = (-(camera_normal[0]*p->x + camera_normal[1]*p->y + camera_normal[2]*p->z) <= 0.0);
    }

    if ((!draw_back_faces)&&is_back_face)
        {
        // Back culling...
        return;
        }
    if (optr->has_texture == 0) 
            {
            // calculate the color of each vertex according to the lights and the orientation of the camera and object.
            calculate_lighting(optr, ti);
            }
    // if it has reached this point, I must draw all its triangles
    for (i = 1; i<(optr->face_table[ti].num_vertices-1); i++)  // draw as triangles: two triangles with 4 vertices, 3 with five...
        draw_triangle(optr, ti, i, is_back_face);

    if (draw_normals == 1) draw_face_normal(optr, ti);
}




static void draw(void)
{
    float u,v;
    int i,j;
    object3d *auxptr;
    double spotlight_direction[3];


    // objects are required in order to draw
    // cannot draw without objects
    if (object_list_ptr ==0) return;

    // clear viewport...
    if (objects == 1) glClear( GL_DEPTH_BUFFER_BIT|GL_COLOR_BUFFER_BIT );
        else 
        {
            if (draw_all == 0) glClear( GL_DEPTH_BUFFER_BIT|GL_COLOR_BUFFER_BIT );
        }

    // obtain the matrix that converts to the camera reference system
    compute_camera_matrix();

    // obtain the matrix that converts the camera's reference system to the normalized cube
    if (parallel == 1) compute_parallel_projection_matrix();
      else compute_perspective_projection_matrix();

    // the selected object's spotlight, at the object's position,
    // pointing where it points, its +z axis 
    if (selected_ptr != 0)
        {
        double *m = selected_ptr->mptr->m;
        double dlen;

        lights[2].pos[0] = m[3];  lights[2].pos[1] = m[7];  lights[2].pos[2] = m[11];
        lights[2].dir[0] = m[2];  lights[2].dir[1] = m[6];  lights[2].dir[2] = m[10];

        // the axis measures 1 unless the object was scaled
        dlen = sqrt(lights[2].dir[0]*lights[2].dir[0] + lights[2].dir[1]*lights[2].dir[1]
                    + lights[2].dir[2]*lights[2].dir[2]);
        if (dlen > 0.0)
            {
            lights[2].dir[0] /= dlen; lights[2].dir[1] /= dlen; lights[2].dir[2] /= dlen;
            }
        }

    // update the lights' information in the camera view (both positions and directions)
    for (i = 0; i < NUM_LIGHTS; i++)
    {
        if (lights[i].onoff == 0) continue;               // lights that are off aren't used
        if (i == 3) continue;                             // the camera's spotlight is set below

        if (lights[i].type == 0 || lights[i].type == 2)   // the sun and the spotlights have a direction
            mxv(lights[i].camdir, M_cam, lights[i].dir);

        if (lights[i].type == 1 || lights[i].type == 2)   // the bulb and the spotlights have a position
            {
            point3 world_pos, cam_pos;

            world_pos.x = lights[i].pos[0];
            world_pos.y = lights[i].pos[1];
            world_pos.z = lights[i].pos[2];
            mxp(&cam_pos, M_cam, world_pos);
            lights[i].campos[0] = cam_pos.x;
            lights[i].campos[1] = cam_pos.y;
            lights[i].campos[2] = cam_pos.z;
            }
    }
    
    // the camera's spotlight is always at the camera, pointing where it looks
    lights[3].campos[0] = 0.0; lights[3].campos[1] = 0.0; lights[3].campos[2] = 0.0;
    lights[3].camdir[0] = 0.0; lights[3].camdir[1] = 0.0; lights[3].camdir[2] = -1.0;

    if (objects == 1)
        {
        if (draw_all == 1)
            {
            //printf("drawing objects\n");
            for (auxptr =object_list_ptr; auxptr != 0; auxptr = auxptr->hptr)
                {
                if (object_view == 1 && auxptr == selected_ptr) continue;
                // record how the camera sees the object in the object's own structure
                obtain_camera_view(auxptr);
                //printf("I have the object in the camera view\n");
                for (i =0; i < auxptr->num_faces; i++)
                    {
                    draw_polygon(auxptr,i);
                    }
                }
            }
        else
            {
            // record how the camera sees the object in the object's own structure
            obtain_camera_view(selected_ptr);
            for (i =0; i < selected_ptr->num_faces; i++)
                {
                draw_polygon(selected_ptr,i);
                }
            }
        }
    else
        {
        // record how the camera sees the object in the object's own structure
        obtain_camera_view(selected_ptr);
        draw_polygon(selected_ptr,face_index);
        }
    glFlush();
}

// Compute the normal of each face from its first three vertices, in the object's own coordinates.
// N = (P1 - P0) x (P2 - P0).
void calculate_object_normals(object3d *optr)
{
    int i, k, ind, ind0, ind1, ind2;
    double a[3], b[3], len;
    double *N;
    point3 *p0, *p1, *p2;

    for (i = 0; i < optr->num_faces; i++)
        {
        // the first three vertices of the face
        ind0 = optr->face_table[i].vertex_ind_table[0];
        ind1 = optr->face_table[i].vertex_ind_table[1];
        ind2 = optr->face_table[i].vertex_ind_table[2];
        p0 = &(optr->vertex_table[ind0].coord);
        p1 = &(optr->vertex_table[ind1].coord);
        p2 = &(optr->vertex_table[ind2].coord);

        // two edges starting at P0
        a[0] = p1->x - p0->x;  a[1] = p1->y - p0->y;  a[2] = p1->z - p0->z;
        b[0] = p2->x - p0->x;  b[1] = p2->y - p0->y;  b[2] = p2->z - p0->z;

        // N = a x b
        N = optr->face_table[i].N;
        N[0] = a[1]*b[2] - a[2]*b[1];
        N[1] = a[2]*b[0] - a[0]*b[2];
        N[2] = a[0]*b[1] - a[1]*b[0];

        // make it length 1
        len = sqrt(N[0]*N[0] + N[1]*N[1] + N[2]*N[2]);
        if (len > 0.0)
            {
            N[0] /= len;
            N[1] /= len;
            N[2] /= len;
            }
        }
    
    // vertex normals: the average of the normals of all the faces that share each vertex
    for (i = 0; i < optr->num_vertices; i++)
        {
        optr->vertex_table[i].N[0] = 0.0;
        optr->vertex_table[i].N[1] = 0.0;
        optr->vertex_table[i].N[2] = 0.0;
        }

    // each face adds its normal to each of its vertices
    for (i = 0; i < optr->num_faces; i++)
        for (k = 0; k < optr->face_table[i].num_vertices; k++)
            {
            ind = optr->face_table[i].vertex_ind_table[k];
            optr->vertex_table[ind].N[0] += optr->face_table[i].N[0];
            optr->vertex_table[ind].N[1] += optr->face_table[i].N[1];
            optr->vertex_table[ind].N[2] += optr->face_table[i].N[2];
            }

    // make each sum length 1
    for (i = 0; i < optr->num_vertices; i++)
        {
        N = optr->vertex_table[i].N;
        len = sqrt(N[0]*N[0] + N[1]*N[1] + N[2]*N[2]);
        if (len > 0.0)
            {
            N[0] /= len;
            N[1] /= len;
            N[2] /= len;
            }
        }
}

// Read the materials of file_name into material_table, one material per line:
// name  ka.r ka.g ka.b  kd.r kd.g kd.b  ks.r ks.g ks.b  ns
void load_materials(char *file_name)
{
    FILE *f;
    char line[256];
    material *m;
    double ns;

    num_materials = 0;
    f = fopen(file_name, "r");
    if (f == NULL)
        {
        printf("The materials file does not exist (%s)\n", file_name);
        return;
        }

    while (fgets(line, sizeof(line), f) != NULL && num_materials < MAX_MATERIALS)
        {
        if (line[0] == '#' || line[0] == '\n' || line[0] == '\r') continue;

        m = &material_table[num_materials];
        if (sscanf(line, "%31s %lf %lf %lf %lf %lf %lf %lf %lf %lf %lf",
                   m->name,
                   &m->ka.r, &m->ka.g, &m->ka.b,
                   &m->kd.r, &m->kd.g, &m->kd.b,
                   &m->ks.r, &m->ks.g, &m->ks.b,
                   &ns) == 11)
            {
            m->ns = (int) ns;
            num_materials++;
            }
        }
    fclose(f);
    printf("%d materials read from %s\n", num_materials, file_name);
}

void read_from_file(char *file_name, object3d **foptrptr)
{
int i,retval;
object3d *optr;

    printf("Reading data from file %s\n",file_name);
    optr = (object3d *)malloc(sizeof(object3d));
    optr->rgb.r = 0;
    //int read_wavefront(char * file_name, object3d * object_ptr) {
    retval = read_wavefront(file_name, optr);
    if (retval != 0) 
         {
         printf("I had problems while reading data from file %s\n",file_name_buffer);
         free(optr);
         }
       else
         {
         optr->mptr = (mlist *)malloc(sizeof(mlist));
         for (i=0; i<16; i++) optr->mptr->m[i] = 0;
         optr->mptr->m[0] = 1.0;
         optr->mptr->m[5] = 1.0;
         optr->mptr->m[10] = 1.0;
         optr->mptr->m[15] = 1.0;
         optr->mptr->hptr = 0;

         // material: a random one from the table, or a default one if there is no table
         if (num_materials > 0)
             {
             i = rand() % num_materials;
             optr->ka = material_table[i].ka;
             optr->kd = material_table[i].kd;
             optr->ks = material_table[i].ks;
             optr->ns = material_table[i].ns;
             printf("material: %s\n", material_table[i].name);
             }
           else
             {
             optr->ka.r = 1.0; optr->ka.g = 1.0; optr->ka.b = 1.0;
             optr->kd.r = 1.0; optr->kd.g = 1.0; optr->kd.b = 1.0;
             optr->ks.r = 0.0; optr->ks.g = 0.0; optr->ks.b = 0.0;
             optr->ns = 1;
             }

         //printf("the information goes to the object or camera list...\n");
         optr->hptr = *foptrptr;
         *foptrptr = optr;
         //printf("calculating normals\n");
         //for (i = 0; i< optr->num_vertices; i++) printf("%lf %lf %lf\n", optr->vertex_table[i].coord.x,optr->vertex_table[i].coord.y,optr->vertex_table[i].coord.z);
         calculate_object_normals(optr);
         selected_ptr = optr;
         if (optr->has_texture && (texture_buffer ==0))
            {
            // we put the information of the texture in the buffer pointed by texture_buffer. The dimensions of the texture are loaded into texture_width and texture_height
            retval = load_ppm("testura.ppm", &texture_buffer, &texture_width, &texture_height);
            if (retval !=1) 
                {
                printf("The texture file does not exist (testura.ppm)\n");
                optr->has_texture=0;
                //exit(-1);
                }
            }
         }
     //printf("data read\n");
}

// Matrix that rotates 5 degrees around the x axis.
// dir == 1 rotates +5 degrees, dir == 0 rotates -5 degrees.
void rotate_x(double m[16], int dir)
{
    int i;
    double c = cos(5.0 * 3.14159265358979 / 180.0);
    double s = sin(5.0 * 3.14159265358979 / 180.0);

    if (dir == 0) s = -s;

    for (i = 0; i < 16; i++) m[i] = 0.0;
    m[0] = 1.0;
    m[5] = c; m[6] = -s;
    m[9] = s; m[10] = c;
    m[15] = 1.0;
}

// Matrix that rotates 5 degrees around the y axis.
// dir == 1 rotates +5 degrees, dir == 0 rotates -5 degrees.
void rotate_y(double m[16], int dir)
{
    int i;
    double c = cos(5.0 * 3.14159265358979 / 180.0);
    double s = sin(5.0 * 3.14159265358979 / 180.0);

    if (dir == 0) s = -s;

    for (i = 0; i < 16; i++) m[i] = 0.0;
    m[0] = c; m[2] = s;
    m[5] = 1.0;
    m[8] = -s; m[10] = c;
    m[15] = 1.0;
}

// Matrix that rotates 5 degrees around the z axis.
// dir == 1 rotates +5 degrees, dir == 0 rotates -5 degrees.
void rotate_z(double m[16], int dir)
{
    int i;
    double c = cos(5.0 * 3.14159265358979 / 180.0);
    double s = sin(5.0 * 3.14159265358979 / 180.0);

    if (dir == 0) s = -s;

    for (i = 0; i < 16; i++) m[i] = 0.0;
    m[0] = c; m[1] = -s;
    m[4] = s; m[5] = c;
    m[10] = 1.0;
    m[15] = 1.0;
}

// Rotate the sun (rotation mode) or move the bulb (translation mode) around or along a world axis.
// axis: 0 -> x, 1 -> y, 2 -> z
void transform_light(int axis, int dir)
{
    double R[16], new_dir[3];
    double step = 0.1;

    if (transformation == 'r')
    {
        if (axis == 0) rotate_x(R, dir);
          else if (axis == 1) rotate_y(R, dir);
          else rotate_z(R, dir);
        mxv(new_dir, R, lights[0].dir);
        lights[0].dir[0] = new_dir[0];
        lights[0].dir[1] = new_dir[1];
        lights[0].dir[2] = new_dir[2];
    }
    else
    {
        if (dir == 0) step = -step;
        lights[1].pos[axis] += step;
    }
}

// Matrix that translates 0.02 along an axis.
// axis: 0=x, 1=y, 2=z
// dir = 1 means right/up/in, dir = 0 means left/down/out
void translate(double m[16], int axis, int dir)
{
    int i;
    double d = 0.02;

    if (dir == 0) d = -d;

    for (i = 0; i < 16; i++) m[i] = 0.0;
    m[0] = 1.0; m[5] = 1.0; m[10] = 1.0; m[15] = 1.0;
    m[3 + 4*axis] = d; // m[3], m[7] or m[11] depending on axis
}

// Build in m the matrix that translates by (dx, dy, dz).
void translate_by(double m[16], double dx, double dy, double dz)
{
    int i;

    for (i = 0; i < 16; i++) m[i] = 0.0;
    m[0] = 1.0; m[5] = 1.0; m[10] = 1.0; m[15] = 1.0;
    m[3] = dx; m[7] = dy; m[11] = dz;
}

// Matrix that scales.
// dir == 1, object grows by 5%, dir == 0, object shrinks by 5%.
void scale(double m[16], int dir)
{
    int i;
    double k = 1.05;

    if (dir == 0) k = 1.0 / k;

    for (i = 0; i < 16; i++) m[i] = 0.0;
    m[0] = k; m[5] = k; m[10] = k;
    m[15] = 1.0;
}

// Orbit the camera around the selected object (analysis mode).
// In camera coordinates the object is at (0, 0, -d), so bring it to the origin,
// rotate with R, and take it back.
void orbit_camera(double R[16])
{
    double d, dx, dy, dz;
    double T1[16], T2[16], A[16], O[16];

    // d: distance from the camera to the object
    dx = selected_ptr->mptr->m[3]  - camera_mptr->m[3];
    dy = selected_ptr->mptr->m[7]  - camera_mptr->m[7];
    dz = selected_ptr->mptr->m[11] - camera_mptr->m[11];
    d = sqrt(dx*dx + dy*dy + dz*dz);

    translate_by(T1, 0.0, 0.0, -d);
    translate_by(T2, 0.0, 0.0, d);
    mxm(A, R, T2);      // A = R · T(0,0,d)
    mxm(O, T1, A);      // O = T(0,0,-d) · R · T(0,0,d)
    apply_transformation_to_camera_right(O);
}


void x_transformation(int dir)
{

if (camera == 0) // I am transforming the object
    {
    double T[16];

    if (transformation =='r')
        {
        rotate_x(T, dir);
        }
    else
        {
        translate(T, 0, dir);
        }
    if (local_transformation == 1) apply_transformation_to_object_right(T);
    else apply_transformation_to_object_left(T);
    }
  else 
    if (camera == 1) // I am transforming the camera
      {
      if (local_transformation == 1)// in flight mode, look left/right (rotation around y)
        {          
            double T[16];

            rotate_y(T, dir);
            apply_transformation_to_camera_right(T);
        }
      else // analysis mode
        {
        if (selected_ptr !=0)
            {
                // analyze the selected object from farther right or left (by rotating!)
                double R[16];

                rotate_y(R, dir);
                orbit_camera(R);
            }

        }
      }
    else   // transforming the lights
    {
        // rotate the sun or move the bulb
        transform_light(0, dir);
    }
}

void y_transformation(int dir)
{

if (camera == 0) // I am transforming the object
    {
    double T[16];

    if (transformation =='r')
        {
        rotate_y(T, dir); 
        }
    else
        {
        translate(T, 1, dir);
        }
    if (local_transformation == 1) apply_transformation_to_object_right(T);
    else apply_transformation_to_object_left(T);
    }
  else 
    if (camera == 1) // I am transforming the camera
      {
      if (local_transformation == 1)// in flight mode, look left/right (rotation around y)
        {
            double T[16];

            rotate_x(T, dir);
            apply_transformation_to_camera_right(T);
        }
      else // analysis mode
        {
        if (selected_ptr !=0)
            {
                // analyze the selected object from above or below (by rotating!)
                double R[16];

                rotate_x(R, 1- dir);
                orbit_camera(R);
            }

        }
      }
    else   // transforming the lights
    {
        // rotate the sun or move the bulb
        transform_light(1, dir);
    }   
}

void z_transformation(int dir)
{
if (camera == 0) // I am transforming the object
    {
    double T[16];
    
    if (transformation =='r')
        {
        rotate_z(T, dir);
        }
    else
        {
        translate(T, 2, dir);
        } 
    if (local_transformation == 1) apply_transformation_to_object_right(T);
    else apply_transformation_to_object_left(T);
    }
  else   // transformation to the camera
    if (camera == 1) 
      {
            if (local_transformation == 1) // in flight mode always move the camera forward or backward
        {
            double T[16];

            translate(T, 2, 1 - dir);
            apply_transformation_to_camera_right(T);
        }
        else // analysis mode
        {
        if (selected_ptr != 0)
            {
            double T[16];

            if (transformation == 'r')
                {
                // rotation in analysis mode (roll): around the camera's own z axis.
                // That axis is the line of sight, which passes through the object, so it stays centred
                rotate_z(T, dir);
                apply_transformation_to_camera_right(T);
                }
            else
                {
                // move closer to the object or away from it, without passing it
                double d, dx, dy, dz;
                double step = 0.1;           // distance moved per key press
                double min_distance = 0.5;   // never get closer than this to the object

                dx = selected_ptr->mptr->m[3]  - camera_mptr->m[3];
                dy = selected_ptr->mptr->m[7]  - camera_mptr->m[7];
                dz = selected_ptr->mptr->m[11] - camera_mptr->m[11];
                d = sqrt(dx*dx + dy*dy + dz*dz);

                if (dir == 1 && d - step < min_distance) return;   // too close

                // forward is the camera's -z
                if (dir == 1) translate_by(T, 0.0, 0.0, -step);
                  else translate_by(T, 0.0, 0.0, step);
                apply_transformation_to_camera_right(T);
                }
            }
        }
      }
    else   // transforming the lights
    {
        // move the bulb in the world or rotate the sun?
        transform_light(2, dir);
    }
}

void undo()
{
    mlist *old_ptr;

    if (camera == 1) // undo the last camera transformation
        {
        if (camera_mptr->hptr == 0) return;   // keep the initial camera
        old_ptr = camera_mptr;
        camera_mptr = old_ptr->hptr;
        free(old_ptr);
        return;
        }

    if (selected_ptr == 0) return;
    if (selected_ptr->mptr->hptr == 0) return;
    old_ptr = selected_ptr->mptr;
    selected_ptr->mptr = old_ptr->hptr;
    free(old_ptr);
}

void delete_selected_object()
{
    object3d *optr, *prev_ptr;
    mlist *matrix_ptr;
    int i;

    // if no object selected, return
    if (selected_ptr == 0) return;
    optr = selected_ptr;

    // remove the object from the list of objects
    if (object_list_ptr == optr) object_list_ptr = optr->hptr;
      else
        {
        prev_ptr = object_list_ptr;
        while (prev_ptr->hptr != optr) prev_ptr = prev_ptr->hptr;
        prev_ptr->hptr = optr->hptr;
        }

    // select the next object on the list, if the deleted was the last, 
    // select the first object
    selected_ptr = optr->hptr;
    if (selected_ptr == 0) selected_ptr = object_list_ptr;
    face_index = 0;

    // free each matrix in the stack
    while (optr->mptr != 0)
        {
        matrix_ptr = optr->mptr;
        optr->mptr = matrix_ptr->hptr;
        free(matrix_ptr);
        }

    // free the tables and the object
    for (i = 0; i < optr->num_faces; i++) free(optr->face_table[i].vertex_ind_table);
    free(optr->face_table);
    free(optr->vertex_table);
    free(optr);
}

// Aim the camera at the selected object without moving it.
// E stays where it is, at is the object's position, and the current Yc is used as up.
void point_camera_at_object()
{
    double E[3], at[3], up[3], dir[3], cross[3];
    mlist *new_ptr;

    if (selected_ptr == 0) return;

    // current camera position and vertical Yc
    E[0]  = camera_mptr->m[3];  E[1]  = camera_mptr->m[7];  E[2]  = camera_mptr->m[11];
    up[0] = camera_mptr->m[1];  up[1] = camera_mptr->m[5];  up[2] = camera_mptr->m[9];

    // object position
    at[0] = selected_ptr->mptr->m[3];
    at[1] = selected_ptr->mptr->m[7];
    at[2] = selected_ptr->mptr->m[11];

    // if the camera is exactly on the object
    if (E[0] == at[0] && E[1] == at[1] && E[2] == at[2]) return;

    // if up is parallel to the new viewing direction, look_at cannot build Xc,
    // use the world's vertical instead, or the world's -z if that is parallel too
    dir[0] = at[0] - E[0];  dir[1] = at[1] - E[1];  dir[2] = at[2] - E[2];
    cross[0] = up[1]*dir[2] - up[2]*dir[1];
    cross[1] = up[2]*dir[0] - up[0]*dir[2];
    cross[2] = up[0]*dir[1] - up[1]*dir[0];
    // 1e-12 since floating point operations are not exact
    if (cross[0]*cross[0] + cross[1]*cross[1] + cross[2]*cross[2] < 1e-12)
        {
        up[0] = 0.0; up[1] = 1.0; up[2] = 0.0;
        if (dir[0] == 0.0 && dir[2] == 0.0) { up[1] = 0.0; up[2] = -1.0; }
        }

    // new camera on top of the stack
    new_ptr = (mlist *)malloc(sizeof(mlist));
    look_at(new_ptr->m, E, at, up);
    new_ptr->hptr = camera_mptr;
    camera_mptr = new_ptr;
}

// Widen (dir == 1) or narrow (dir == 0) the window of the active projection by 10%.
// A wider window means the camera sees more of the scene, so everything looks smaller.
void scale_view_volume(int dir)
{
    double k = 1.1;

    if (dir == 0) k = 1.0 / k;

    if (parallel == 1)
        {
        proj_parallel_left *= k;   proj_parallel_right *= k;
        proj_parallel_bottom *= k; proj_parallel_top *= k;
        }
    else
        {
        proj_perspective_left *= k;   proj_perspective_right *= k;
        proj_perspective_bottom *= k; proj_perspective_top *= k;
        }
}

// Widen (dir == 1) or narrow (dir == 0) the cone of both spotlights by 2 degrees.
// aperture stores the cosine of the cone's half angle, so the angle is recovered with acos.
void change_spotlight_aperture(int dir)
{
    int i;
    double angle;
    double step      = 2.0  * 3.14159265358979 / 180.0;   // 2 degrees
    double min_angle = 2.0  * 3.14159265358979 / 180.0;   // never narrower than 2 degrees
    double max_angle = 80.0 * 3.14159265358979 / 180.0;   // never wider than 80 degrees

    for (i = 2; i <= 3; i++)
    {
        angle = acos(lights[i].aperture);
        if (dir == 1) angle += step;
          else angle -= step;
        if (angle < min_angle) angle = min_angle;
        if (angle > max_angle) angle = max_angle;
        lights[i].aperture = cos(angle);
    }
    printf("spotlight aperture: %.0f degrees\n", angle * 180.0 / 3.14159265358979);
}

void print_state()
{
if (camera == 0)
    {
    if (local_transformation == 1) printf("\nyou are transforming the object (local transformation)\n");
        else printf("\nyou are transforming the object (global transformation)\n");
    }
if (camera == 1) 
    {
    if (local_transformation == 1) printf("\nyou are transforming the camera in flight mode\n");
        else printf("\nyou are transforming the camera in analysis mode\n");
    }
if (camera == 2)
    {
    printf("\nyou are transforming the lights\n");
    }
if (transformation=='t') printf("Translation is active\n");
    else printf("Rotations are active\n");
if (object_view) printf("you are showing the object's viewpoint (press `C` to switch to the camera's)\n");
}

// This function will be called whenever the user pushes one key
static void keyboard (unsigned char key, int x, int y)
{
int retval;
int i;
FILE *obj_file;

switch(key)
	{
	case 13: 
	        if (object_list_ptr != 0)  // it must do nothing if there is no object
	                         // if there is no object, do nothing
	            {
	            face_index ++;  // if it is the last one, make it the first
		                // but what if it is the last one? It must be controlled!
		    if (face_index == selected_ptr->num_faces) 
		        {
		        face_index = 0;
		        if ((draw_all == 1) && (objects == 0))
		            {
		            glClear( GL_DEPTH_BUFFER_BIT|GL_COLOR_BUFFER_BIT );
		            glFlush();
		            }
		        }
		    }
		break;
	case 'd':
		if (draw_all == 1) draw_all = 0;
		    else draw_all = 1;
		break;
	case 'o':
		if (objects == 1) objects = 0;
		    else objects = 1;
		break;
	case 'c':
	        if (camera ==0) // I am transforming the object.
	            {
	            if (object_view == 1) // if I am in the object view, I can switch to transforming lights, not the camera.
	                {
	                camera =2;
	                printf("you are going to transform the lights (you are in the object view)\n");
	                }
		        else 
		            {
		            camera = 1;
		            local_transformation = 1;  // I will enter flight mode
	                 printf("you are going to transform the camera (you are in flight mode)\n");
		            }
	            }
	          else
		    {
		    if (camera == 1) 
		            {
		            camera = 2;
	                printf("you are going to transform the light \n");
	                }
		        else 
		            {
		            camera = 0;
		            local_transformation = 1;  // I will enter flight mode
	                    printf("you are going to transform the object (you have local transformation) \n");
		            }
		    } 
		break;
	case 'C':
		if (object_view == 1) object_view = 0;
		    else 
		        {
		        object_view = 1;
		        if (camera == 1) 
		            {
		            camera=0;
	                }
		        local_transformation = 1;
		        printf("you entered the object view and transformations will be applied locally \n");
		        }
		break;
	case 'l':
		if (lines_only == 1) lines_only = 0;
		    else lines_only = 1;
		break;
	case 't':
	        transformation = 't';
	        printf("translations\n");
		break;
	case 'r':
		transformation = 'r';
		printf("rotations\n");
		break;
	case 'n':
	        if (draw_normals == 0)
	            {
	            draw_normals = 1;
		    printf("normals will be drawn\n");
		    }
		  else
	            {
	            draw_normals = 0;
		    printf("normals will not be drawn\n");
		    }
		break;
	case 'b':
		if (draw_back_faces == 1) 
		    {
		    draw_back_faces = 0;
		    printf("back faces will not be drawn\n");
		    }
		  else 
		    {
		    draw_back_faces = 1;
		    printf("back faces will be drawn in red\n");
		    }
		break;
	case 'g':
	        if (object_view == 0) // in the object view the transformation will always be local.
	            {
	            if (local_transformation == 1)
	                    {
	                    local_transformation = 0;
	                    if ((camera==1) &&(selected_ptr!=0)) 
	                        {
	                        point_camera_at_object();
	                        //print_matrix16(M_kam);
	                        }
	                    }
	                else local_transformation = 1;
	            }
	          else printf("transformations in the object view are always local\n");
		break;
    case 'x':
                x_transformation(1);
                break;
    case 'y':
                y_transformation(1);
                break;
    case 'z':
                z_transformation(1);
                break;
    case 'X':
                x_transformation(0);
                break;
    case 'Y':
                y_transformation(0);
                break;
    case 'Z':
                z_transformation(0);
                break;
    case 'u':
                undo();
                break;
    case 8:
    case 127:
                delete_selected_object();
                // if the object list is now empty, clear the screen
                if (object_list_ptr == 0)
                {
                    glClear( GL_DEPTH_BUFFER_BIT|GL_COLOR_BUFFER_BIT );
                    glFinish();
                }
                break;
	case 'p':
		if (parallel == 1) 
		    {
		    printf("it must be shown in perspective\n");
		    parallel = 0;
		    }
		    else
		    {
		    printf("it must be shown in parallel\n");
		     parallel = 1;
		    }
		break;
	case 's':  // smooth lighting
	        if (flatmode == 0)
	            {
	            flatmode = 1;
		    printf("fixed lighting over the entire polygon\n");
		    }
		  else
	            {
	            flatmode = 0;
		    printf("smooth lighting\n");
		    }
		break;
	case '1':
		// turn the sun on/off
		lights[0].onoff = !lights[0].onoff;
		if (lights[0].onoff) printf("the sun is on\n");
		  else printf("the sun is off\n");
		break;
	case '2':
        // turn the bulb on/off
		lights[1].onoff = !lights[1].onoff;
		if (lights[1].onoff) printf("the bulb is on\n");
		  else printf("the bulb is off\n");
		break;
	case '3':
		// turn the object's spotlight on/off
		lights[2].onoff = !lights[2].onoff;
		if (lights[2].onoff) printf("the object's spotlight is on\n");
		  else printf("the object's spotlight is off\n");
		break;
	case '4':
		// turn the camera's spotlight on/off
		lights[3].onoff = !lights[3].onoff;
		if (lights[3].onoff) printf("the camera's spotlight is on\n");
		  else printf("the camera's spotlight is off\n");
		break;
	case '+':
		if (camera == 2) 
		    {
                // Increase the spotlight aperture
		        change_spotlight_aperture(1);
		    }
		else 
		    {
		    if (camera == 1)
		        {// Increase the camera's viewing volume
                    scale_view_volume(1);
		        }
                else
                    { // Make object grow
                    double S[16];

                    scale(S, 1);
                    if (local_transformation == 1) apply_transformation_to_object_right(S);
                    else apply_transformation_to_object_left(S);
                    }
		    }
		break;
	case '-':
		if (camera == 2) 
		    {
                // Decrease the spotlight aperture
		        change_spotlight_aperture(0);
		    }
		else 
		    {
		    if (camera == 1)
		        {// Decrease the camera's viewing volume
                    scale_view_volume(0);
		        }
                else
		        { // Make object shrink
		        double S[16];

		        scale(S, 0);
		        if (local_transformation == 1) apply_transformation_to_object_right(S);
		        else apply_transformation_to_object_left(S);
		        }
		    }
		break;
	case 'f':
	        /*Ask for file*/
	        printf("enter the file name\n"); 
	        scanf("%s", &(file_name_buffer[0]));
	        read_from_file(file_name_buffer,&object_list_ptr);
	        face_index = 0;
	        if ((local_transformation==0)&&(camera==1) &&(selected_ptr!=0)) point_camera_at_object();
                break;
    case 9: /* <TAB> */
            if (object_list_ptr != 0) // it must do nothing without an object
                            // if there is no object, do nothing
                {
                selected_ptr = selected_ptr->hptr;
                /*The selection is circular, thus if we move out of the list we go back to the first element*/
                if (selected_ptr == 0) selected_ptr = object_list_ptr;
                face_index =0; // the selected polygon is the first one
                if ((local_transformation == 0)&&(camera==1))
                    {
                    // the camera must be pointed at the object!!
                    point_camera_at_object();
                    }
                }
            break;
	case 27:  // <ESC>
		exit( 0 );
		break;
	default:
		printf("%d %c\n", key, key );
	}
print_state();
// The screen must be drawn to show the new triangle
glutPostRedisplay();
}


void update_viewport (int width, int height)
{
if (width < height)  viewport_size = width;
    else  viewport_size = height;
glViewport(0,0,viewport_size,viewport_size);
printf("new number of lines = %d\n",viewport_size);
}
       
int main(int argc, char** argv)
{
int retval,i;

	printf(" Triangles: internal points and texture\n Triangles with internal points and texture \n");
	printf("Press <ESC> to finish\n");
	glutInit(&argc,argv);
	glutInitDisplayMode ( GLUT_RGB|GLUT_DEPTH );
	viewport_size = 500;
	glutInitWindowSize ( viewport_size, viewport_size );
	glutInitWindowPosition ( 100, 100 );
	glutCreateWindow( "KBG/GO praktika" );

	glutDisplayFunc( draw );
	glutKeyboardFunc( keyboard );
	glutReshapeFunc( update_viewport);
	/* we put the information of the texture in the buffer pointed by texture_buffer. The dimensions of the texture are loaded into texture_width and texture_height
        retval = load_ppm("testura.ppm", &texture_buffer, &texture_width, &texture_height);
        if (retval !=1) 
            {
            printf("The texture file does not exist (testura.ppm)\n");
            exit(-1);
            }
             */ 
    texture_buffer =0; texture_width=0;texture_height=0;
	glClearColor( 0.0f, 0.0f, 0.7f, 1.0f );
	glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
        glEnable(GL_DEPTH_TEST); // enable the depth test (Z-buffer)
        glDepthFunc(GL_GREATER);  glClearDepth(0.0);// Draw the largest
        //glMatrixMode(GL_PROJECTION);
        //glLoadIdentity();
        //glOrtho(-1.0, 1.0, -1.0, 1.0, 1.0, -1.0);
        //glMatrixMode(GL_MODELVIEW);
        draw_all = 1;
        lines_only = 0;
        objects = 1;
        camera = 0;
        object_list_ptr = 0;
        selected_ptr = 0;
        transformation = 'r';
        local_transformation =1;
        object_view =0;
        draw_normals = 0;
        flatmode = 0;
        parallel = 1;
        draw_back_faces = 1;

        // initialize the camera; it is initially located at (0,0,2.5)
        {
            double E[3]  = {2, 2, 2};
            double at[3] = {0.0, 0.0, 0.0};
            double up[3] = {0.0, 1.0, 0.0};

            camera_mptr = (mlist *)malloc(sizeof(mlist));
            look_at(camera_mptr->m, E, at, up);
            camera_mptr->hptr = 0;
            proj_perspective_left = -0.1; proj_perspective_right = 0.1;
            proj_perspective_bottom = -0.1; proj_perspective_top = 0.1;
            proj_perspective_near = 0.1; proj_perspective_far = 15.0;

            proj_parallel_left = -1.0; proj_parallel_right = 1.0;
            proj_parallel_bottom = -1.0; proj_parallel_top = 1.0;
            proj_parallel_near = 0.0; proj_parallel_far = 15.0;
        }

        
        // initialize the lights
        Ia.r = 0.3; Ia.g = 0.3; Ia.b = 0.3; 

        // all the lights start off
        for (i = 0; i < NUM_LIGHTS; i++) lights[i].onoff = 0;
        lights[0].type = 0;    // sun: only a direction
        lights[1].type = 1;    // bulb: only a position
        lights[2].type = 2;    // spotlight: position and direction
        lights[3].type = 2;

        // 0: the sun, white, on.
        lights[0].onoff = 1;
        lights[0].I.r = 1.0; lights[0].I.g = 1.0; lights[0].I.b = 1.0;
        lights[0].dir[0] = 0.57735; lights[0].dir[1] = -0.57735; lights[0].dir[2] = -0.57735;

        // 1: the bulb, white, off.
        lights[1].I.r = 1.0; lights[1].I.g = 1.0; lights[1].I.b = 1.0;
        lights[1].pos[0] = 0.0; lights[1].pos[1] = 1.5; lights[1].pos[2] = 1.0;

        // 2: the selected object's spotlight, and 3: the camera's spotlight. White and off.
        // Their positions and directions are updated in every draw, from the object and the camera.
        // aperture is the cosine of the cone's half angle: cos(20 degrees) = 0.94
        for (i = 2; i <= 3; i++)
            {
            lights[i].I.r = 1.0; lights[i].I.g = 1.0; lights[i].I.b = 1.0;
            lights[i].aperture = 0.94;
            }

        // a different random sequence on each run, then the material table
        srand((unsigned) time(NULL));
        load_materials("materials.txt");
        
        if (argc>1) read_from_file(argv[1],&object_list_ptr);
            else 
            {
            // load some objects by default
            
            read_from_file("airplane.obj",&object_list_ptr);
            if (selected_ptr != 0) 
                { selected_ptr->mptr->m[3] = -1.0;
                }   
            read_from_file("airplane.obj",&object_list_ptr);
            if (selected_ptr != 0)
                { selected_ptr->mptr->m[3] = 1.0;
                }   
            read_from_file("airplane.obj",&object_list_ptr);
            if (selected_ptr != 0) 
                { 
                selected_ptr->mptr->m[7] = -0.4;
                selected_ptr->mptr->m[11] = 0.5;
                }   
            read_from_file("airplane.obj",&object_list_ptr);
            if (selected_ptr != 0) 
                { selected_ptr->mptr->m[11] = -0.7;
                }        
            read_from_file("airplane.obj",&object_list_ptr);
            if (selected_ptr != 0) 
                { selected_ptr->mptr->m[7] = 0.7;
                }
                             
            // read_from_file("z-1+1.obj",&object_list_ptr);
            // read_from_file("abioia-1+1.obj",&object_list_ptr);
            // read_from_file("triangles-1+1.obj",&object_list_ptr);
            }
        print_state();
	glutMainLoop();

	return 0;   
}
