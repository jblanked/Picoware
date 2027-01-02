struct Triangle3D
{
    float x1;
    float y1;
    float z1;
    float x2;
    float y2;
    float z2;
    float x3;
    float y3;
    float z3;
    int color;
    int wireframe;
};

int triangle3d_init(struct Triangle3D *t, float x1, float y1, float z1, float x2, float y2, float z2, float x3, float y3, float z3, int color, int wireframe)
{
    t->x1 = x1;
    t->y1 = y1;
    t->z1 = z1;
    t->x2 = x2;
    t->y2 = y2;
    t->z2 = z2;
    t->x3 = x3;
    t->y3 = y3;
    t->z3 = z3;
    t->color = color;
    t->wireframe = wireframe;
    return 0;
}

int triangle3d_init_vectors(struct Triangle3D *t, struct Vector *v1, struct Vector *v2, struct Vector *v3, int color, int wireframe)
{
    t->x1 = v1->x;
    t->y1 = v1->y;
    t->z1 = v1->z;
    t->x2 = v2->x;
    t->y2 = v2->y;
    t->z2 = v2->z;
    t->x3 = v3->x;
    t->y3 = v3->y;
    t->z3 = v3->z;
    t->color = color;
    t->wireframe = wireframe;
    return 0;
}

void triangle3d_get_center(struct Triangle3D *t, struct Vector *out)
{
    out->x = (t->x1 + t->x2 + t->x3) / 3.0;
    out->y = (t->y1 + t->y2 + t->y3) / 3.0;
    out->z = (t->z1 + t->z2 + t->z3) / 3.0;
    out->integer = 0;
}

int triangle3d_is_facing_camera(struct Triangle3D *t, struct Vector *camera_pos)
{
    float e1x = t->x2 - t->x1;
    float e1y = t->y2 - t->y1;
    float e1z = t->z2 - t->z1;
    float e2x = t->x3 - t->x1;
    float e2y = t->y3 - t->y1;
    float e2z = t->z3 - t->z1;
    float nx = e1y * e2z - e1z * e2y;
    float ny = e1z * e2x - e1x * e2z;
    float nz = e1x * e2y - e1y * e2x;
    float cx = (t->x1 + t->x2 + t->x3) / 3.0;
    float cy = (t->y1 + t->y2 + t->y3) / 3.0;
    float cz = (t->z1 + t->z2 + t->z3) / 3.0;
    float dot = nx * (camera_pos->x - cx) + ny * (0.5 - cy) + nz * (camera_pos->y - cz);
    if (dot > 0.0)
    {
        return 1;
    }
    return 0;
}

struct Triangle3D *triangle3d_new(float x1, float y1, float z1, float x2, float y2, float z2, float x3, float y3, float z3, int color, int wireframe)
{
    struct Triangle3D *t = (struct Triangle3D *)malloc(sizeof(struct Triangle3D));
    if (!t)
    {
        return 0;
    }
    triangle3d_init(t, x1, y1, z1, x2, y2, z2, x3, y3, z3, color, wireframe);
    return t;
}

void triangle3d_free(struct Triangle3D *t)
{
    if (t)
    {
        free(t);
    }
}
