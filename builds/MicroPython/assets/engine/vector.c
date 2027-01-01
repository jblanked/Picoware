struct Vector
{
    float x;
    float y;
    float z;
    int integer;
};

int vector_init(struct Vector *v, float x, float y, float z, int integer)
{
    v->x = x;
    v->y = y;
    v->z = z;
    v->integer = integer;
    return 0;
}

int vector_add(struct Vector *out, struct Vector *a, struct Vector *b)
{
    out->x = a->x + b->x;
    out->y = a->y + b->y;
    out->z = a->z + b->z;
    out->integer = a->integer;
    return 0;
}

int vector_sub(struct Vector *out, struct Vector *a, struct Vector *b)
{
    out->x = a->x - b->x;
    out->y = a->y - b->y;
    out->z = a->z - b->z;
    out->integer = a->integer;
    return 0;
}

int vector_mul(struct Vector *out, struct Vector *a, struct Vector *b)
{
    out->x = a->x * b->x;
    out->y = a->y * b->y;
    out->z = a->z * b->z;
    out->integer = a->integer;
    return 0;
}

int vector_div(struct Vector *out, struct Vector *a, struct Vector *b)
{
    out->x = a->x / b->x;
    out->y = a->y / b->y;
    out->z = a->z / b->z;
    out->integer = a->integer;
    return 0;
}

int vector_addf(struct Vector *out, struct Vector *a, float b)
{
    out->x = a->x + b;
    out->y = a->y + b;
    out->z = a->z + b;
    out->integer = a->integer;
    return 0;
}

int vector_subf(struct Vector *out, struct Vector *a, float b)
{
    out->x = a->x - b;
    out->y = a->y - b;
    out->z = a->z - b;
    out->integer = a->integer;
    return 0;
}

int vector_mulf(struct Vector *out, struct Vector *a, float b)
{
    out->x = a->x * b;
    out->y = a->y * b;
    out->z = a->z * b;
    out->integer = a->integer;
    return 0;
}

int vector_divf(struct Vector *out, struct Vector *a, float b)
{
    out->x = a->x / b;
    out->y = a->y / b;
    out->z = a->z / b;
    out->integer = a->integer;
    return 0;
}

int vector_rotate_y(struct Vector *out, struct Vector *a, float angle)
{
    float cos_a = cosf(angle);
    float sin_a = sinf(angle);
    out->x = a->x * cos_a - a->z * sin_a;
    out->y = a->y;
    out->z = a->x * sin_a + a->z * cos_a;
    out->integer = a->integer;
    return 0;
}

int vector_scale(struct Vector *out, struct Vector *a, float sx, float sy, float sz)
{
    out->x = a->x * sx;
    out->y = a->y * sy;
    out->z = a->z * sz;
    out->integer = a->integer;
    return 0;
}

int vector_translate(struct Vector *out, struct Vector *a, float dx, float dy, float dz)
{
    out->x = a->x + dx;
    out->y = a->y + dy;
    out->z = a->z + dz;
    out->integer = a->integer;
    return 0;
}

int vector_eq(struct Vector *a, struct Vector *b)
{
    if (a->x == b->x && a->y == b->y && a->z == b->z)
    {
        return 1;
    }
    return 0;
}

int vector_ne(struct Vector *a, struct Vector *b)
{
    if (a->x != b->x || a->y != b->y || a->z != b->z)
    {
        return 1;
    }
    return 0;
}
