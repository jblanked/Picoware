struct Image
{
    struct Vector size;
    char *data;
    char *mask;
    int is_8bit;
    char *path;
    int use_storage;
};

int image_init(struct Image *img, float w, float h, int is_8bit)
{
    img->size.x = w;
    img->size.y = h;
    img->size.z = 0.0;
    img->size.integer = 0;
    img->data = 0;
    img->mask = 0;
    img->is_8bit = is_8bit;
    img->path = 0;
    img->use_storage = 0;
    return 0;
}

int image_get_data_size(struct Image *img)
{
    int w = (int)img->size.x;
    int h = (int)img->size.y;
    if ((float)w != img->size.x || (float)h != img->size.y || w < 1 || h < 1)
    {
        return 0;
    }
    if (img->is_8bit)
    {
        return w * h;
    }
    return w * h * 2;
}

int image_get_mask_size(struct Image *img)
{
    int w = (int)img->size.x;
    int h = (int)img->size.y;
    if ((float)w != img->size.x || (float)h != img->size.y || w < 1 || h < 1)
    {
        return 0;
    }
    return (w * h + 7) / 8;
}

int image_has_data(struct Image *img)
{
    if (img->data)
    {
        return 1;
    }
    return 0;
}

int image_has_mask(struct Image *img)
{
    if (img->mask)
    {
        return 1;
    }
    return 0;
}

int image_set_data(struct Image *img, char *source, int length)
{
    int data_size = image_get_data_size(img);
    if (!source || data_size == 0 || length < data_size)
    {
        return 0;
    }
    char *copy = (char *)malloc(data_size);
    if (!copy)
    {
        return 0;
    }
    memcpy(copy, source, data_size);
    if (img->data)
    {
        free(img->data);
    }
    img->data = copy;
    return 1;
}

int image_set_mask(struct Image *img, char *source, int length)
{
    int mask_size = image_get_mask_size(img);
    if (!img->is_8bit || !source || mask_size == 0 || length != mask_size)
    {
        return 0;
    }
    char *copy = (char *)malloc(mask_size);
    if (!copy)
    {
        return 0;
    }
    memcpy(copy, source, mask_size);
    if (img->mask)
    {
        free(img->mask);
    }
    img->mask = copy;
    return 1;
}

int image_set_path(struct Image *img, char *source)
{
    if (!source || source[0] == 0)
    {
        if (img->path)
        {
            free(img->path);
        }
        img->path = 0;
        return 1;
    }
    char *copy = (char *)malloc(strlen(source) + 1);
    if (!copy)
    {
        return 0;
    }
    memcpy(copy, source, strlen(source) + 1);
    if (img->path)
    {
        free(img->path);
    }
    img->path = copy;
    return 1;
}

int image_init_data(struct Image *img, float w, float h, int is_8bit, char *data, int length)
{
    image_init(img, w, h, is_8bit);
    if (data)
    {
        image_set_data(img, data, length);
    }
    return 0;
}

int image_get_data(struct Image *img, char *buffer, int buffer_size)
{
    int data_size = image_get_data_size(img);
    if (!buffer || data_size == 0 || data_size > buffer_size)
    {
        return 0;
    }
    if (img->data)
    {
        memcpy(buffer, img->data, data_size);
        return 1;
    }
    return 0;
}

int image_get_mask(struct Image *img, char *buffer, int buffer_size)
{
    int mask_size = image_get_mask_size(img);
    if (!buffer || mask_size == 0 || mask_size > buffer_size)
    {
        return 0;
    }
    if (img->mask)
    {
        memcpy(buffer, img->mask, mask_size);
        return 1;
    }
    return 0;
}

int image_use_storage_enabled(struct Image *img) { return img->use_storage; }

int image_render(struct Image *img, int x, int y)
{
    int data_size = image_get_data_size(img);
    if (data_size == 0 || !img->data)
    {
        return 0;
    }
    if (img->is_8bit)
    {
        lcd_blit(x, y, (int)img->size.x, (int)img->size.y, img->data);
    }
    else
    {
        lcd_blit_16bit(x, y, (int)img->size.x, (int)img->size.y, img->data);
    }
    return 1;
}

int image_render_position(struct Image *img, struct Vector *position)
{
    return image_render(img, (int)position->x, (int)position->y);
}

int image_render_masked(struct Image *img, int x, int y, int dst_width, int dst_height)
{
    if (!img->data || !img->mask)
    {
        return 0;
    }
    return image_render(img, x, y);
}

int image_free(struct Image *img)
{
    if (img->data)
    {
        free(img->data);
        img->data = 0;
    }
    if (img->mask)
    {
        free(img->mask);
        img->mask = 0;
    }
    if (img->path)
    {
        free(img->path);
        img->path = 0;
    }
    return 0;
}

struct Image *image_new(float w, float h, int is_8bit)
{
    struct Image *img = (struct Image *)malloc(sizeof(struct Image));
    if (!img)
    {
        return 0;
    }
    image_init(img, w, h, is_8bit);
    return img;
}

int image_destroy(struct Image *img)
{
    if (!img)
    {
        return 0;
    }
    image_free(img);
    free(img);
    return 0;
}

struct Image *image_new_data(float w, float h, int is_8bit, char *data, int length)
{
    struct Image *img = image_new(w, h, is_8bit);
    if (!img)
    {
        return 0;
    }
    if (data && !image_init_data(img, w, h, is_8bit, data, length))
    {
        image_destroy(img);
        return 0;
    }
    return img;
}
