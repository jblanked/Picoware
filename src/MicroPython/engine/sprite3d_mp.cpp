#include "sprite3d_mp.h"
#include "pico-game-engine/engine/sprite3d.hpp"

static inline Sprite3D *sprite3d_get_context(sprite3d_mp_obj_t *self)
{
    return static_cast<Sprite3D *>(self->context);
}

mp_obj_t sprite3d_mp_init(void *context, bool psramAllowed, bool useStorage)
{
    sprite3d_mp_obj_t *sprite3d = mp_obj_malloc_with_finaliser(sprite3d_mp_obj_t, &sprite3d_mp_type);
    sprite3d->base.type = &sprite3d_mp_type;
    sprite3d->context = context ? context : ENGINE_MEM_NEW Sprite3D(psramAllowed, useStorage);
    if (!sprite3d->context)
    {
        sprite3d->freed = true;
        mp_raise_msg(&mp_type_MemoryError, MP_ERROR_TEXT("unable to allocate Sprite3D"));
    }
    sprite3d->freed = false;
    Sprite3D *ctx = sprite3d_get_context(sprite3d);
    Vector pos = ctx->getPosition();
    sprite3d->position_obj = vector_mp_init(pos.x, pos.y, pos.z, pos.integer);
    sprite3d->owned = context ? false : true;
    return MP_OBJ_FROM_PTR(sprite3d);
}

void sprite3d_mp_print(const mp_print_t *print, mp_obj_t self_in, mp_print_kind_t kind)
{
    (void)kind;
    sprite3d_mp_obj_t *self = static_cast<sprite3d_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    if (self->freed)
        return;
    Sprite3D *ctx = sprite3d_get_context(self);
    Vector pos = ctx->getPosition();
    mp_print_str(print, "Sprite3D(");
    mp_print_str(print, "type=");
    mp_obj_print_helper(print, mp_obj_new_int(ctx->getType()), PRINT_REPR);
    mp_print_str(print, ", position=(");
    mp_obj_print_helper(print, mp_obj_new_float(pos.x), PRINT_REPR);
    mp_print_str(print, ", ");
    mp_obj_print_helper(print, mp_obj_new_float(pos.y), PRINT_REPR);
    mp_print_str(print, ", ");
    mp_obj_print_helper(print, mp_obj_new_float(pos.z), PRINT_REPR);
    mp_print_str(print, "), rotation_y=");
    mp_obj_print_helper(print, mp_obj_new_float(ctx->getRotation()), PRINT_REPR);
    mp_print_str(print, ", scale_factor=");
    mp_obj_print_helper(print, mp_obj_new_float(ctx->getScale()), PRINT_REPR);
    mp_print_str(print, ", active=");
    mp_obj_print_helper(print, ctx->isActive() ? mp_const_true : mp_const_false, PRINT_REPR);
    mp_print_str(print, ", triangle_count=");
    mp_obj_print_helper(print, mp_obj_new_int(ctx->getTriangleCount()), PRINT_REPR);
    mp_print_str(print, ")");
}

mp_obj_t sprite3d_mp_make_new(const mp_obj_type_t *type, size_t n_args, size_t n_kw, const mp_obj_t *args)
{
    // Arguments: psramAllowed (bool, optional)
    mp_arg_check_num(n_args, n_kw, 0, 2, true);
    bool psramAllowed = n_args > 0 ? mp_obj_is_true(args[0]) : ENGINE_SPRITE3D_PSRAM_DEFAULT;
    bool useStorage = n_args > 1 ? mp_obj_is_true(args[1]) : false;
    return sprite3d_mp_init(nullptr, psramAllowed, useStorage);
}

mp_obj_t sprite3d_mp_del(mp_obj_t self_in)
{
    sprite3d_mp_obj_t *self = static_cast<sprite3d_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    if (!self)
        return mp_const_none;
    Sprite3D *ctx = sprite3d_get_context(self);
    if (ctx)
    {
        if (self->owned)
        {
            ENGINE_MEM_DELETE ctx;
            ctx = nullptr;
        }
    }
    self->context = nullptr;
    self->freed = true;
    self->position_obj = MP_OBJ_NULL;
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(sprite3d_mp_del_obj, sprite3d_mp_del);

void sprite3d_mp_attr(mp_obj_t self_in, qstr attribute, mp_obj_t *destination)
{
    sprite3d_mp_obj_t *self = static_cast<sprite3d_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    if (destination[0] == MP_OBJ_NULL)
    {
        // load attributes
        Sprite3D *ctx = sprite3d_get_context(self);
        switch (attribute)
        {
        case MP_QSTR_position:
            destination[0] = self->position_obj;
            break;
        case MP_QSTR_rotation_y:
            destination[0] = mp_obj_new_float(ctx->getRotation());
            break;
        case MP_QSTR_scale_factor:
            destination[0] = mp_obj_new_float(ctx->getScale());
            break;
        case MP_QSTR_type:
            destination[0] = mp_obj_new_int(ctx->getType());
            break;
        case MP_QSTR_active:
            destination[0] = mp_obj_new_bool(ctx->isActive());
            break;
        case MP_QSTR_triangle_count:
            destination[0] = mp_obj_new_int(ctx->getTriangleCount());
            break;
        case MP_QSTR_has_texture:
            destination[0] = mp_obj_new_bool(ctx->hasTexture());
            break;
        case MP_QSTR_depth_sort_enabled:
            destination[0] = mp_obj_new_bool(ctx->isDepthSortEnabled());
            break;
        case MP_QSTR___del__:
            destination[0] = MP_OBJ_FROM_PTR(&sprite3d_mp_del_obj);
            destination[1] = self_in;
            break;
        default:
            destination[1] = MP_OBJ_SENTINEL;
            return;
        };
    }
    else if (destination[1] != MP_OBJ_NULL)
    {
        // store attributes
        switch (attribute)
        {
        case MP_QSTR_position:
            sprite3d_mp_set_position(self_in, destination[1]);
            break;
        case MP_QSTR_rotation_y:
            sprite3d_mp_set_rotation_y(self_in, destination[1]);
            break;
        case MP_QSTR_scale_factor:
            sprite3d_mp_set_scale(self_in, destination[1]);
            break;
        case MP_QSTR_active:
            sprite3d_mp_set_active(self_in, destination[1]);
            break;
        default:
            return; // Fail
        };
        destination[0] = MP_OBJ_NULL;
    }
}

mp_obj_t sprite3d_mp_add_triangle(size_t n_args, const mp_obj_t *args)
{
    // sprite3d_mp_obj_t self, float x1, float y1, float z1, float x2, float y2, float z2, float x3, float y3, float z3, uint16_t color (optional), bool wireframe (optional)
    if (n_args < 10 || n_args > 12)
    {
        mp_raise_TypeError(MP_ERROR_TEXT("add_triangle requires 10, 11, or 12 arguments"));
    }
    sprite3d_mp_obj_t *self = static_cast<sprite3d_mp_obj_t *>(MP_OBJ_TO_PTR(args[0]));
    Sprite3D *ctx = sprite3d_get_context(self);
    float x1 = mp_obj_get_float(args[1]);
    float y1 = mp_obj_get_float(args[2]);
    float z1 = mp_obj_get_float(args[3]);
    float x2 = mp_obj_get_float(args[4]);
    float y2 = mp_obj_get_float(args[5]);
    float z2 = mp_obj_get_float(args[6]);
    float x3 = mp_obj_get_float(args[7]);
    float y3 = mp_obj_get_float(args[8]);
    float z3 = mp_obj_get_float(args[9]);
    uint16_t color = n_args > 10 ? static_cast<uint16_t>(mp_obj_get_int(args[10])) : 0x0000;
    bool wireframe = n_args > 11 ? mp_obj_is_true(args[11]) : true;
    return ctx->addTriangle(x1, y1, z1, x2, y2, z2, x3, y3, z3, color, wireframe) ? mp_const_true : mp_const_false;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(sprite3d_mp_add_triangle_obj, 10, 12, sprite3d_mp_add_triangle);

mp_obj_t sprite3d_mp_get_triangle(mp_obj_t self_in, mp_obj_t index_obj)
{
    sprite3d_mp_obj_t *self = static_cast<sprite3d_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    Sprite3D *ctx = sprite3d_get_context(self);
    Triangle3D *triangle = m_new_obj_maybe(Triangle3D);
    if (!triangle)
        mp_raise_ValueError(MP_ERROR_TEXT("failed to allocate triangle"));
    mp_int_t index = mp_obj_get_int(index_obj);
    if (index < 0 || index >= ctx->getTriangleCount() || !ctx->getTriangle(static_cast<uint16_t>(index), *triangle))
        mp_raise_ValueError(MP_ERROR_TEXT("triangle index out of range"));
    return triangle3d_mp_init(triangle);
}
static MP_DEFINE_CONST_FUN_OBJ_2(sprite3d_mp_get_triangle_obj, sprite3d_mp_get_triangle);

mp_obj_t sprite3d_mp_update_triangle(size_t n_args, const mp_obj_t *args)
{
    if (n_args < 11 || n_args > 13)
        mp_raise_TypeError(MP_ERROR_TEXT("update_triangle requires 10 to 12 arguments"));
    sprite3d_mp_obj_t *self = static_cast<sprite3d_mp_obj_t *>(MP_OBJ_TO_PTR(args[0]));
    Sprite3D *ctx = sprite3d_get_context(self);
    mp_int_t index = mp_obj_get_int(args[1]);
    if (index < 0 || index >= ctx->getTriangleCount())
        mp_raise_ValueError(MP_ERROR_TEXT("triangle index out of range"));
    uint16_t color = n_args > 11 ? static_cast<uint16_t>(mp_obj_get_int(args[11])) : 0x0000;
    bool wireframe = n_args > 12 ? mp_obj_is_true(args[12]) : true;
    return ctx->updateTriangle(static_cast<uint16_t>(index), mp_obj_get_float(args[2]), mp_obj_get_float(args[3]), mp_obj_get_float(args[4]),
                               mp_obj_get_float(args[5]), mp_obj_get_float(args[6]), mp_obj_get_float(args[7]),
                               mp_obj_get_float(args[8]), mp_obj_get_float(args[9]), mp_obj_get_float(args[10]),
                               color, wireframe)
               ? mp_const_true
               : mp_const_false;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(sprite3d_mp_update_triangle_obj, 11, 13, sprite3d_mp_update_triangle);

mp_obj_t sprite3d_mp_clear(mp_obj_t self_in)
{
    // Arguments: self
    sprite3d_mp_obj_t *self = static_cast<sprite3d_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    Sprite3D *ctx = sprite3d_get_context(self);
    ctx->clear();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(sprite3d_mp_clear_obj, sprite3d_mp_clear);

mp_obj_t sprite3d_mp_clear_triangles(mp_obj_t self_in)
{
    // Arguments: self
    sprite3d_mp_obj_t *self = static_cast<sprite3d_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    Sprite3D *ctx = sprite3d_get_context(self);
    ctx->clearTriangles();
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(sprite3d_mp_clear_triangles_obj, sprite3d_mp_clear_triangles);

mp_obj_t sprite3d_mp_create_humanoid(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, height (optional), color (optional)
    sprite3d_mp_obj_t *self = static_cast<sprite3d_mp_obj_t *>(MP_OBJ_TO_PTR(args[0]));
    Sprite3D *ctx = sprite3d_get_context(self);
    float height = n_args > 1 ? mp_obj_get_float(args[1]) : 1.8f;
    uint16_t color = n_args > 2 ? static_cast<uint16_t>(mp_obj_get_int(args[2])) : 0x0000;
    return ctx->createHumanoid(height, color) ? mp_const_true : mp_const_false;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(sprite3d_mp_create_humanoid_obj, 1, 3, sprite3d_mp_create_humanoid);

mp_obj_t sprite3d_mp_create_tree(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, height (optional), color (optional)
    sprite3d_mp_obj_t *self = static_cast<sprite3d_mp_obj_t *>(MP_OBJ_TO_PTR(args[0]));
    Sprite3D *ctx = sprite3d_get_context(self);
    float height = n_args > 1 ? mp_obj_get_float(args[1]) : 2.0f;
    uint16_t color = n_args > 2 ? static_cast<uint16_t>(mp_obj_get_int(args[2])) : 0x0000;
    return ctx->createTree(height, color) ? mp_const_true : mp_const_false;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(sprite3d_mp_create_tree_obj, 1, 3, sprite3d_mp_create_tree);

mp_obj_t sprite3d_mp_create_house(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, width (optional), height (optional), color (optional)
    sprite3d_mp_obj_t *self = static_cast<sprite3d_mp_obj_t *>(MP_OBJ_TO_PTR(args[0]));
    Sprite3D *ctx = sprite3d_get_context(self);
    float width = n_args > 1 ? mp_obj_get_float(args[1]) : 2.0f;
    float height = n_args > 2 ? mp_obj_get_float(args[2]) : 2.5f;
    uint16_t color = n_args > 3 ? static_cast<uint16_t>(mp_obj_get_int(args[3])) : 0x0000;
    return ctx->createHouse(width, height, color) ? mp_const_true : mp_const_false;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(sprite3d_mp_create_house_obj, 1, 4, sprite3d_mp_create_house);

mp_obj_t sprite3d_mp_create_pillar(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, height (optional), radius (optional), color (optional)
    sprite3d_mp_obj_t *self = static_cast<sprite3d_mp_obj_t *>(MP_OBJ_TO_PTR(args[0]));
    Sprite3D *ctx = sprite3d_get_context(self);
    float height = n_args > 1 ? mp_obj_get_float(args[1]) : 3.0f;
    float radius = n_args > 2 ? mp_obj_get_float(args[2]) : 0.3f;
    uint16_t color = n_args > 3 ? static_cast<uint16_t>(mp_obj_get_int(args[3])) : 0x0000;
    return ctx->createPillar(height, radius, color) ? mp_const_true : mp_const_false;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(sprite3d_mp_create_pillar_obj, 1, 4, sprite3d_mp_create_pillar);

mp_obj_t sprite3d_mp_create_wall(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, x, y, z, width (optional), height (optional), depth (optional), color (optional)
    sprite3d_mp_obj_t *self = static_cast<sprite3d_mp_obj_t *>(MP_OBJ_TO_PTR(args[0]));
    Sprite3D *ctx = sprite3d_get_context(self);
    float x = mp_obj_get_float(args[1]);
    float y = mp_obj_get_float(args[2]);
    float z = mp_obj_get_float(args[3]);
    float width = n_args > 4 ? mp_obj_get_float(args[4]) : 4.0f;
    float height = n_args > 5 ? mp_obj_get_float(args[5]) : 1.5f;
    float depth = n_args > 6 ? mp_obj_get_float(args[6]) : 0.2f;
    uint16_t color = n_args > 7 ? static_cast<uint16_t>(mp_obj_get_int(args[7])) : 0x0000;
    return ctx->createWall(x, y, z, width, height, depth, color) ? mp_const_true : mp_const_false;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(sprite3d_mp_create_wall_obj, 4, 8, sprite3d_mp_create_wall);

mp_obj_t sprite3d_mp_create_cube(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, x, y, z, width, height, depth, color (optional)
    sprite3d_mp_obj_t *self = static_cast<sprite3d_mp_obj_t *>(MP_OBJ_TO_PTR(args[0]));
    Sprite3D *ctx = sprite3d_get_context(self);
    float x = mp_obj_get_float(args[1]);
    float y = mp_obj_get_float(args[2]);
    float z = mp_obj_get_float(args[3]);
    float width = mp_obj_get_float(args[4]);
    float height = mp_obj_get_float(args[5]);
    float depth = mp_obj_get_float(args[6]);
    uint16_t color = n_args > 7 ? static_cast<uint16_t>(mp_obj_get_int(args[7])) : 0x0000;
    return ctx->createCube(x, y, z, width, height, depth, color) ? mp_const_true : mp_const_false;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(sprite3d_mp_create_cube_obj, 7, 8, sprite3d_mp_create_cube);

mp_obj_t sprite3d_mp_create_cylinder(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, x, y, z, radius, height, segments, color (optional)
    sprite3d_mp_obj_t *self = static_cast<sprite3d_mp_obj_t *>(MP_OBJ_TO_PTR(args[0]));
    Sprite3D *ctx = sprite3d_get_context(self);
    float x = mp_obj_get_float(args[1]);
    float y = mp_obj_get_float(args[2]);
    float z = mp_obj_get_float(args[3]);
    float radius = mp_obj_get_float(args[4]);
    float height = mp_obj_get_float(args[5]);
    uint8_t segments = static_cast<uint8_t>(mp_obj_get_int(args[6]));
    uint16_t color = n_args > 7 ? static_cast<uint16_t>(mp_obj_get_int(args[7])) : 0x0000;
    return ctx->createCylinder(x, y, z, radius, height, segments, color) ? mp_const_true : mp_const_false;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(sprite3d_mp_create_cylinder_obj, 7, 8, sprite3d_mp_create_cylinder);

mp_obj_t sprite3d_mp_create_sphere(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, x, y, z, radius, segments, color (optional)
    sprite3d_mp_obj_t *self = static_cast<sprite3d_mp_obj_t *>(MP_OBJ_TO_PTR(args[0]));
    Sprite3D *ctx = sprite3d_get_context(self);
    float x = mp_obj_get_float(args[1]);
    float y = mp_obj_get_float(args[2]);
    float z = mp_obj_get_float(args[3]);
    float radius = mp_obj_get_float(args[4]);
    uint8_t segments = static_cast<uint8_t>(mp_obj_get_int(args[5]));
    uint16_t color = n_args > 6 ? static_cast<uint16_t>(mp_obj_get_int(args[6])) : 0x0000;
    return ctx->createSphere(x, y, z, radius, segments, color) ? mp_const_true : mp_const_false;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(sprite3d_mp_create_sphere_obj, 6, 7, sprite3d_mp_create_sphere);

mp_obj_t sprite3d_mp_create_triangular_prism(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, x, y, z, width, height, depth, color (optional)
    sprite3d_mp_obj_t *self = static_cast<sprite3d_mp_obj_t *>(MP_OBJ_TO_PTR(args[0]));
    Sprite3D *ctx = sprite3d_get_context(self);
    float x = mp_obj_get_float(args[1]);
    float y = mp_obj_get_float(args[2]);
    float z = mp_obj_get_float(args[3]);
    float width = mp_obj_get_float(args[4]);
    float height = mp_obj_get_float(args[5]);
    float depth = mp_obj_get_float(args[6]);
    uint16_t color = n_args > 7 ? static_cast<uint16_t>(mp_obj_get_int(args[7])) : 0x0000;
    return ctx->createTriangularPrism(x, y, z, width, height, depth, color) ? mp_const_true : mp_const_false;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(sprite3d_mp_create_triangular_prism_obj, 7, 8, sprite3d_mp_create_triangular_prism);

mp_obj_t sprite3d_mp_initialize_as_house(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, pos, width, height, rotation, color (optional)
    sprite3d_mp_obj_t *self = static_cast<sprite3d_mp_obj_t *>(MP_OBJ_TO_PTR(args[0]));
    Sprite3D *ctx = sprite3d_get_context(self);
    vector_mp_obj_t *pos_vec = static_cast<vector_mp_obj_t *>(vector_mp_get(args[1]));
    if (!pos_vec)
        mp_raise_TypeError(MP_ERROR_TEXT("expected Vector for position"));
    Vector pos(pos_vec->x, pos_vec->y, pos_vec->z, pos_vec->integer);
    float width = mp_obj_get_float(args[2]);
    float height = mp_obj_get_float(args[3]);
    float rotation = mp_obj_get_float(args[4]);
    uint16_t color = n_args > 5 ? static_cast<uint16_t>(mp_obj_get_int(args[5])) : 0x0000;
    return ctx->initializeAsHouse(pos, width, height, rotation, color) ? mp_const_true : mp_const_false;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(sprite3d_mp_initialize_as_house_obj, 5, 6, sprite3d_mp_initialize_as_house);

mp_obj_t sprite3d_mp_initialize_as_humanoid(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, pos, height, rotation, color (optional)
    sprite3d_mp_obj_t *self = static_cast<sprite3d_mp_obj_t *>(MP_OBJ_TO_PTR(args[0]));
    Sprite3D *ctx = sprite3d_get_context(self);
    vector_mp_obj_t *pos_vec = static_cast<vector_mp_obj_t *>(vector_mp_get(args[1]));
    if (!pos_vec)
        mp_raise_TypeError(MP_ERROR_TEXT("expected Vector for position"));
    Vector pos(pos_vec->x, pos_vec->y, pos_vec->z, pos_vec->integer);
    float height = mp_obj_get_float(args[2]);
    float rotation = mp_obj_get_float(args[3]);
    uint16_t color = n_args > 4 ? static_cast<uint16_t>(mp_obj_get_int(args[4])) : 0x0000;
    return ctx->initializeAsHumanoid(pos, height, rotation, color) ? mp_const_true : mp_const_false;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(sprite3d_mp_initialize_as_humanoid_obj, 4, 5, sprite3d_mp_initialize_as_humanoid);

mp_obj_t sprite3d_mp_initialize_as_pillar(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, pos, height, radius, color (optional)
    sprite3d_mp_obj_t *self = static_cast<sprite3d_mp_obj_t *>(MP_OBJ_TO_PTR(args[0]));
    Sprite3D *ctx = sprite3d_get_context(self);
    vector_mp_obj_t *pos_vec = static_cast<vector_mp_obj_t *>(vector_mp_get(args[1]));
    if (!pos_vec)
        mp_raise_TypeError(MP_ERROR_TEXT("expected Vector for position"));
    Vector pos(pos_vec->x, pos_vec->y, pos_vec->z, pos_vec->integer);
    float height = mp_obj_get_float(args[2]);
    float radius = mp_obj_get_float(args[3]);
    uint16_t color = n_args > 4 ? static_cast<uint16_t>(mp_obj_get_int(args[4])) : 0x0000;
    return ctx->initializeAsPillar(pos, height, radius, color) ? mp_const_true : mp_const_false;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(sprite3d_mp_initialize_as_pillar_obj, 4, 5, sprite3d_mp_initialize_as_pillar);

mp_obj_t sprite3d_mp_initialize_as_tree(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, pos, height, color (optional)
    sprite3d_mp_obj_t *self = static_cast<sprite3d_mp_obj_t *>(MP_OBJ_TO_PTR(args[0]));
    Sprite3D *ctx = sprite3d_get_context(self);
    vector_mp_obj_t *pos_vec = static_cast<vector_mp_obj_t *>(vector_mp_get(args[1]));
    if (!pos_vec)
        mp_raise_TypeError(MP_ERROR_TEXT("expected Vector for position"));
    Vector pos(pos_vec->x, pos_vec->y, pos_vec->z, pos_vec->integer);
    float height = mp_obj_get_float(args[2]);
    uint16_t color = n_args > 3 ? static_cast<uint16_t>(mp_obj_get_int(args[3])) : 0x0000;
    return ctx->initializeAsTree(pos, height, color) ? mp_const_true : mp_const_false;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(sprite3d_mp_initialize_as_tree_obj, 3, 4, sprite3d_mp_initialize_as_tree);

mp_obj_t sprite3d_mp_set_depth_sort_enabled(mp_obj_t self_in, mp_obj_t enabled_obj)
{
    sprite3d_mp_obj_t *self = static_cast<sprite3d_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    Sprite3D *ctx = sprite3d_get_context(self);
    ctx->setDepthSortEnabled(mp_obj_is_true(enabled_obj));
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(sprite3d_mp_set_depth_sort_enabled_obj, sprite3d_mp_set_depth_sort_enabled);

mp_obj_t sprite3d_mp_set_position(mp_obj_t self_in, mp_obj_t position_obj)
{
    sprite3d_mp_obj_t *self = static_cast<sprite3d_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    Sprite3D *ctx = sprite3d_get_context(self);
    vector_mp_obj_t *vec = static_cast<vector_mp_obj_t *>(vector_mp_get(position_obj));
    if (!vec)
        mp_raise_TypeError(MP_ERROR_TEXT("expected Vector for position"));
    ctx->setPosition(Vector(vec->x, vec->y, vec->z, vec->integer));
    self->position_obj = position_obj;
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(sprite3d_mp_set_position_obj, sprite3d_mp_set_position);

mp_obj_t sprite3d_mp_position_set(size_t n_args, const mp_obj_t *args)
{
    sprite3d_mp_obj_t *self = static_cast<sprite3d_mp_obj_t *>(MP_OBJ_TO_PTR(args[0]));
    Sprite3D *ctx = sprite3d_get_context(self);
    float x = mp_obj_get_float(args[1]);
    float y = n_args > 2 ? mp_obj_get_float(args[2]) : ctx->getPosition().y;
    float z = n_args > 3 ? mp_obj_get_float(args[3]) : ctx->getPosition().z;
    ctx->positionSet(x, y, z);
    vector_mp_obj_t *vec = static_cast<vector_mp_obj_t *>(vector_mp_get(self->position_obj));
    if (!vec)
        mp_raise_TypeError(MP_ERROR_TEXT("expected Vector for position"));
    vec->x = x;
    vec->y = y;
    vec->z = z;
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(sprite3d_mp_position_set_obj, 2, 4, sprite3d_mp_position_set);

mp_obj_t sprite3d_mp_set_rotation_y(mp_obj_t self_in, mp_obj_t rotation_obj)
{
    sprite3d_mp_obj_t *self = static_cast<sprite3d_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    Sprite3D *ctx = sprite3d_get_context(self);
    ctx->setRotation(mp_obj_get_float(rotation_obj));
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(sprite3d_mp_set_rotation_y_obj, sprite3d_mp_set_rotation_y);

mp_obj_t sprite3d_mp_set_scale(mp_obj_t self_in, mp_obj_t scale_obj)
{
    sprite3d_mp_obj_t *self = static_cast<sprite3d_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    Sprite3D *ctx = sprite3d_get_context(self);
    ctx->setScale(mp_obj_get_float(scale_obj));
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(sprite3d_mp_set_scale_obj, sprite3d_mp_set_scale);

mp_obj_t sprite3d_mp_set_active(mp_obj_t self_in, mp_obj_t active_obj)
{
    sprite3d_mp_obj_t *self = static_cast<sprite3d_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    Sprite3D *ctx = sprite3d_get_context(self);
    ctx->setActive(mp_obj_is_true(active_obj));
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(sprite3d_mp_set_active_obj, sprite3d_mp_set_active);

mp_obj_t sprite3d_mp_set_wireframe(mp_obj_t self_in, mp_obj_t wireframe_obj)
{
    sprite3d_mp_obj_t *self = static_cast<sprite3d_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    Sprite3D *ctx = sprite3d_get_context(self);
    ctx->setWireframe(mp_obj_is_true(wireframe_obj));
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_2(sprite3d_mp_set_wireframe_obj, sprite3d_mp_set_wireframe);

mp_obj_t sprite3d_mp_from_texture_path(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, path, width, height
    sprite3d_mp_obj_t *self = static_cast<sprite3d_mp_obj_t *>(MP_OBJ_TO_PTR(args[0]));
    const char *path = mp_obj_str_get_str(args[1]);
    uint16_t width = static_cast<uint16_t>(mp_obj_get_int(args[2]));
    uint16_t height = static_cast<uint16_t>(mp_obj_get_int(args[3]));
    Sprite3D *ctx = sprite3d_get_context(self);
    return ctx->fromTexturePath(path, width, height) ? mp_const_true : mp_const_false;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(sprite3d_mp_from_texture_path_obj, 4, 4, sprite3d_mp_from_texture_path);

mp_obj_t sprite3d_mp_from_path(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, path, wireframe (optional)
    sprite3d_mp_obj_t *self = static_cast<sprite3d_mp_obj_t *>(MP_OBJ_TO_PTR(args[0]));
    const char *path = mp_obj_str_get_str(args[1]);
    bool wireframe = true;
    if (n_args > 2)
    {
        wireframe = mp_obj_is_true(args[2]);
    }
    Sprite3D *ctx = sprite3d_get_context(self);
    return ctx->fromPath(path, wireframe) ? mp_const_true : mp_const_false;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(sprite3d_mp_from_path_obj, 2, 3, sprite3d_mp_from_path);

mp_obj_t sprite3d_mp_from_uv_path(mp_obj_t self_in, mp_obj_t path_obj)
{
    // Arguments: self, path
    sprite3d_mp_obj_t *self = static_cast<sprite3d_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    const char *path = mp_obj_str_get_str(path_obj);
    Sprite3D *ctx = sprite3d_get_context(self);
    return ctx->fromUVPath(path) ? mp_const_true : mp_const_false;
}
static MP_DEFINE_CONST_FUN_OBJ_2(sprite3d_mp_from_uv_path_obj, sprite3d_mp_from_uv_path);

mp_obj_t sprite3d_mp_to_path(mp_obj_t self_in, mp_obj_t path_obj)
{
    sprite3d_mp_obj_t *self = static_cast<sprite3d_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    const char *path = mp_obj_str_get_str(path_obj);
    Sprite3D *ctx = sprite3d_get_context(self);
    return ctx->toPath(path) ? mp_const_true : mp_const_false;
}
static MP_DEFINE_CONST_FUN_OBJ_2(sprite3d_mp_to_path_obj, sprite3d_mp_to_path);

mp_obj_t sprite3d_mp_bake_transform(mp_obj_t self_in)
{
    sprite3d_mp_obj_t *self = static_cast<sprite3d_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    Sprite3D *ctx = sprite3d_get_context(self);
    return ctx->bakeTransform() ? mp_const_true : mp_const_false;
}
static MP_DEFINE_CONST_FUN_OBJ_1(sprite3d_mp_bake_transform_obj, sprite3d_mp_bake_transform);

mp_obj_t sprite3d_mp_reserve_triangles(mp_obj_t self_in, mp_obj_t count_in)
{
    sprite3d_mp_obj_t *self = static_cast<sprite3d_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    uint16_t count = static_cast<uint16_t>(mp_obj_get_int(count_in));
    Sprite3D *ctx = sprite3d_get_context(self);
    return ctx->reserveTriangles(count) ? mp_const_true : mp_const_false;
}
static MP_DEFINE_CONST_FUN_OBJ_2(sprite3d_mp_reserve_triangles_obj, sprite3d_mp_reserve_triangles);

mp_obj_t sprite3d_mp_get_texture(size_t n_args, const mp_obj_t *args)
{
    // Arguments: self, buffer
    sprite3d_mp_obj_t *self = static_cast<sprite3d_mp_obj_t *>(MP_OBJ_TO_PTR(args[0]));
    mp_buffer_info_t bufinfo;
    mp_get_buffer_raise(args[1], &bufinfo, MP_BUFFER_WRITE);
    Sprite3D *ctx = sprite3d_get_context(self);
    return ctx->getTexture(bufinfo.buf, bufinfo.len) ? mp_const_true : mp_const_false;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(sprite3d_mp_get_texture_obj, 2, 2, sprite3d_mp_get_texture);

mp_obj_t sprite3d_mp_get_triangle_uvs(mp_obj_t self_in, mp_obj_t index_obj)
{
    sprite3d_mp_obj_t *self = static_cast<sprite3d_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    uint16_t index = static_cast<uint16_t>(mp_obj_get_int(index_obj));
    Sprite3D *ctx = sprite3d_get_context(self);
    float uvs[6];
    if (!ctx->getTriangleUVs(index, uvs))
    {
        return mp_const_none;
    }
    mp_obj_t tuple[6];
    for (uint8_t i = 0; i < 6; i++)
    {
        tuple[i] = mp_obj_new_float(uvs[i]);
    }
    return mp_obj_new_tuple(6, tuple);
}
static MP_DEFINE_CONST_FUN_OBJ_2(sprite3d_mp_get_triangle_uvs_obj, sprite3d_mp_get_triangle_uvs);

mp_obj_t sprite3d_mp_share_storage_file(mp_obj_t self_in, mp_obj_t source_in)
{
    sprite3d_mp_obj_t *self = static_cast<sprite3d_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    sprite3d_mp_obj_t *source = static_cast<sprite3d_mp_obj_t *>(MP_OBJ_TO_PTR(source_in));
    Sprite3D *ctx = sprite3d_get_context(self);
    Sprite3D *source_ctx = sprite3d_get_context(source);
#ifndef ENGINE_ALLOW_STORAGE_SPRITES
    return mp_const_false; // Storage sprites not allowed
#else
    return ctx->shareStorageFile(source_ctx) ? mp_const_true : mp_const_false;
#endif
}
static MP_DEFINE_CONST_FUN_OBJ_2(sprite3d_mp_share_storage_file_obj, sprite3d_mp_share_storage_file);

mp_obj_t sprite3d_mp_open_storage(size_t n_args, const mp_obj_t *args)
{
#ifndef ENGINE_ALLOW_STORAGE_SPRITES
    void(n_args);
    void(args);
    return mp_const_false; // Storage sprites not allowed
#else
    sprite3d_mp_obj_t *self = static_cast<sprite3d_mp_obj_t *>(MP_OBJ_TO_PTR(args[0]));
    const char *path = mp_obj_str_get_str(args[1]);
    size_t buffer_size = 2048;
    void *buffer = nullptr;
    if (n_args > 2)
    {
        buffer_size = mp_obj_get_int(args[2]);
    }
    if (n_args > 3)
    {
        mp_buffer_info_t bufinfo;
        mp_get_buffer_raise(args[3], &bufinfo, MP_BUFFER_READ);
        buffer = bufinfo.buf;
        buffer_size = bufinfo.len;
    }
    Sprite3D *ctx = sprite3d_get_context(self);
    return ctx->openStorage(path, buffer_size, buffer) ? mp_const_true : mp_const_false;
#endif
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(sprite3d_mp_open_storage_obj, 2, 4, sprite3d_mp_open_storage);

mp_obj_t sprite3d_mp_share_texture(mp_obj_t self_in, mp_obj_t source_in)
{
    sprite3d_mp_obj_t *self = static_cast<sprite3d_mp_obj_t *>(MP_OBJ_TO_PTR(self_in));
    sprite3d_mp_obj_t *source = static_cast<sprite3d_mp_obj_t *>(MP_OBJ_TO_PTR(source_in));
    Sprite3D *ctx = sprite3d_get_context(self);
    Sprite3D *source_ctx = sprite3d_get_context(source);
    return ctx->shareTexture(source_ctx) ? mp_const_true : mp_const_false;
}
static MP_DEFINE_CONST_FUN_OBJ_2(sprite3d_mp_share_texture_obj, sprite3d_mp_share_texture);

static const mp_rom_map_elem_t sprite3d_mp_locals_dict_table[] = {
    {MP_ROM_QSTR(MP_QSTR_add_triangle), MP_ROM_PTR(&sprite3d_mp_add_triangle_obj)},
    {MP_ROM_QSTR(MP_QSTR_get_triangle), MP_ROM_PTR(&sprite3d_mp_get_triangle_obj)},
    {MP_ROM_QSTR(MP_QSTR_update_triangle), MP_ROM_PTR(&sprite3d_mp_update_triangle_obj)},
    {MP_ROM_QSTR(MP_QSTR_clear), MP_ROM_PTR(&sprite3d_mp_clear_obj)},
    {MP_ROM_QSTR(MP_QSTR_clear_triangles), MP_ROM_PTR(&sprite3d_mp_clear_triangles_obj)},
    {MP_ROM_QSTR(MP_QSTR_create_humanoid), MP_ROM_PTR(&sprite3d_mp_create_humanoid_obj)},
    {MP_ROM_QSTR(MP_QSTR_create_tree), MP_ROM_PTR(&sprite3d_mp_create_tree_obj)},
    {MP_ROM_QSTR(MP_QSTR_create_house), MP_ROM_PTR(&sprite3d_mp_create_house_obj)},
    {MP_ROM_QSTR(MP_QSTR_create_pillar), MP_ROM_PTR(&sprite3d_mp_create_pillar_obj)},
    {MP_ROM_QSTR(MP_QSTR_create_wall), MP_ROM_PTR(&sprite3d_mp_create_wall_obj)},
    {MP_ROM_QSTR(MP_QSTR_create_cube), MP_ROM_PTR(&sprite3d_mp_create_cube_obj)},
    {MP_ROM_QSTR(MP_QSTR_create_cylinder), MP_ROM_PTR(&sprite3d_mp_create_cylinder_obj)},
    {MP_ROM_QSTR(MP_QSTR_create_sphere), MP_ROM_PTR(&sprite3d_mp_create_sphere_obj)},
    {MP_ROM_QSTR(MP_QSTR_create_triangular_prism), MP_ROM_PTR(&sprite3d_mp_create_triangular_prism_obj)},
    {MP_ROM_QSTR(MP_QSTR_initialize_as_house), MP_ROM_PTR(&sprite3d_mp_initialize_as_house_obj)},
    {MP_ROM_QSTR(MP_QSTR_initialize_as_humanoid), MP_ROM_PTR(&sprite3d_mp_initialize_as_humanoid_obj)},
    {MP_ROM_QSTR(MP_QSTR_initialize_as_pillar), MP_ROM_PTR(&sprite3d_mp_initialize_as_pillar_obj)},
    {MP_ROM_QSTR(MP_QSTR_initialize_as_tree), MP_ROM_PTR(&sprite3d_mp_initialize_as_tree_obj)},
    {MP_ROM_QSTR(MP_QSTR_open_storage), MP_ROM_PTR(&sprite3d_mp_open_storage_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_depth_sort_enabled), MP_ROM_PTR(&sprite3d_mp_set_depth_sort_enabled_obj)},
    {MP_ROM_QSTR(MP_QSTR_position_set), MP_ROM_PTR(&sprite3d_mp_position_set_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_position), MP_ROM_PTR(&sprite3d_mp_set_position_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_rotation_y), MP_ROM_PTR(&sprite3d_mp_set_rotation_y_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_scale), MP_ROM_PTR(&sprite3d_mp_set_scale_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_active), MP_ROM_PTR(&sprite3d_mp_set_active_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_wireframe), MP_ROM_PTR(&sprite3d_mp_set_wireframe_obj)},
    {MP_ROM_QSTR(MP_QSTR_share_storage_file), MP_ROM_PTR(&sprite3d_mp_share_storage_file_obj)},
    {MP_ROM_QSTR(MP_QSTR_share_texture), MP_ROM_PTR(&sprite3d_mp_share_texture_obj)},
    {MP_ROM_QSTR(MP_QSTR_from_path), MP_ROM_PTR(&sprite3d_mp_from_path_obj)},
    {MP_ROM_QSTR(MP_QSTR_from_uv_path), MP_ROM_PTR(&sprite3d_mp_from_uv_path_obj)},
    {MP_ROM_QSTR(MP_QSTR_from_texture_path), MP_ROM_PTR(&sprite3d_mp_from_texture_path_obj)},
    {MP_ROM_QSTR(MP_QSTR_get_texture), MP_ROM_PTR(&sprite3d_mp_get_texture_obj)},
    {MP_ROM_QSTR(MP_QSTR_get_triangle_uvs), MP_ROM_PTR(&sprite3d_mp_get_triangle_uvs_obj)},
    {MP_ROM_QSTR(MP_QSTR_to_path), MP_ROM_PTR(&sprite3d_mp_to_path_obj)},
    {MP_ROM_QSTR(MP_QSTR_bake_transform), MP_ROM_PTR(&sprite3d_mp_bake_transform_obj)},
    {MP_ROM_QSTR(MP_QSTR_reserve_triangles), MP_ROM_PTR(&sprite3d_mp_reserve_triangles_obj)},

    {MP_ROM_QSTR(MP_QSTR_MAX_TRIANGLES_PER_SPRITE), MP_ROM_INT(ENGINE_MAX_TRIANGLES_PER_SPRITE)},

    {MP_ROM_QSTR(MP_QSTR_SPRITE_HUMANOID), MP_ROM_INT(SPRITE_HUMANOID)},
    {MP_ROM_QSTR(MP_QSTR_SPRITE_TREE), MP_ROM_INT(SPRITE_TREE)},
    {MP_ROM_QSTR(MP_QSTR_SPRITE_HOUSE), MP_ROM_INT(SPRITE_HOUSE)},
    {MP_ROM_QSTR(MP_QSTR_SPRITE_PILLAR), MP_ROM_INT(SPRITE_PILLAR)},
    {MP_ROM_QSTR(MP_QSTR_SPRITE_CUSTOM), MP_ROM_INT(SPRITE_CUSTOM)},
};
static MP_DEFINE_CONST_DICT(sprite3d_mp_locals_dict, sprite3d_mp_locals_dict_table);

extern "C"
{
    const mp_obj_type_t sprite3d_mp_type = {
        .base = {&mp_type_type},
        .flags = MP_TYPE_FLAG_HAS_SPECIAL_ACCESSORS,
        .name = MP_QSTR_Sprite3D,
        .slot_index_make_new = 1,
        .slot_index_print = 2,
        .slot_index_attr = 3,
        .slot_index_locals_dict = 4,
        .slots = {
            (const void *)sprite3d_mp_make_new,
            (const void *)sprite3d_mp_print,
            (const void *)sprite3d_mp_attr,
            (const void *)&sprite3d_mp_locals_dict,
        },
    };
}