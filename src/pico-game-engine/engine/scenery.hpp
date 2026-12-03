#pragma once
#include "callback.hpp"
#include "camera.hpp"
#include "vector.hpp"
#include "../engine_config.hpp"

#include ENGINE_MEM_INCLUDE
#ifdef ENGINE_USE_PSRAM
#include "triangle_psram.hpp"
#endif

class Scenery
{
public:
    Scenery()
        : items(nullptr),
          order(nullptr),
          capacity(0),
          count(0),
          next(0),
          dirty(false),
          ordered(false),
          projected(false),
          drawObject(),
          view()
#ifdef ENGINE_USE_PSRAM
          ,
          psramItems(TrianglePSRAM::INVALID)
#endif
    {
    }
    ~Scenery() { release(); }
    Scenery(const Scenery &) = delete;
    Scenery &operator=(const Scenery &) = delete;

    bool add(float x, float y)
    {
        if (count >= capacity)
            return false;
#ifdef ENGINE_USE_PSRAM
        const Item item = {x, y};
        ENGINE_PSRAM_WRITE(psramItems + (uint32_t)count * (uint32_t)sizeof(Item), &item, sizeof(Item));
#else
        if (!items)
            return false;
        items[count].x = x;
        items[count].y = y;
#endif
        if (!order)
            return false;
        order[count] = count;
        ++count;
        dirty = true;
        return true;
    }

    void clear() { count = 0; }

    int getCount() const { return count; }

    void release()
    {
#ifdef ENGINE_USE_PSRAM
        if (psramItems != TrianglePSRAM::INVALID)
        {
            TrianglePSRAM::release();
            psramItems = TrianglePSRAM::INVALID;
        }
#else
        if (items)
            ENGINE_MEM_FREE(items);
        items = nullptr;
#endif

        if (order)
            ENGINE_MEM_FREE(order);
        order = nullptr;
        capacity = 0;
        count = 0;
        drawObject = CallbackSceneryDraw();
    }

    bool reserve(int size)
    {
        if (size <= capacity)
            return true;
        int *newOrder = (int *)ENGINE_MEM_MALLOC(size * sizeof(int));
        if (!newOrder)
            return false;
#ifdef ENGINE_USE_PSRAM
        if (size <= 0 || size > 0xFFFFFFFFu / (uint32_t)sizeof(Item))
        {
            ENGINE_MEM_FREE(newOrder);
            return false;
        }
        const uint32_t address = TrianglePSRAM::reserveBytes((uint32_t)size * (uint32_t)sizeof(Item));
        if (address == TrianglePSRAM::INVALID)
        {
            ENGINE_MEM_FREE(newOrder);
            newOrder = nullptr;
            return false;
        }
        if (count > 0)
        {
            Item item;
            for (int i = 0; i < count; ++i)
            {
                ENGINE_PSRAM_READ(psramItems + (uint32_t)i * (uint32_t)sizeof(Item), &item, sizeof(Item));
                ENGINE_PSRAM_WRITE(address + (uint32_t)i * (uint32_t)sizeof(Item), &item, sizeof(Item));
            }
        }
        TrianglePSRAM::retain();
        psramItems = address;
#else
        Item *newItems = (Item *)ENGINE_MEM_MALLOC(size * sizeof(Item));
        if (!newItems)
        {
            ENGINE_MEM_FREE(newOrder);
            newOrder = nullptr;
            return false;
        }
        for (int i = 0; i < count; ++i)
            newItems[i] = items[i];
        ENGINE_MEM_FREE(items);
        items = newItems;
#endif
        for (int i = 0; i < count; ++i)
            newOrder[i] = order[i];
        ENGINE_MEM_FREE(order);
        order = newOrder;
        capacity = size;
        return true;
    }

    void setDraw(const CallbackSceneryDraw &callback) { drawObject = callback; }

private:
    friend class Level;

    struct Item
    {
        float x;
        float y;
    };

    // Per-frame calls from Level
    void begin(const Camera &camera, bool alongView, bool depthOrdered, bool resort)
    {
        view = camera;
        projected = alongView;
        ordered = depthOrdered;
        next = 0;
        if (ordered && (resort || dirty))
            sort();
    }

    void drawBefore(const Vector &position, Draw *draw, Game *game)
    {
        const float limit = depth(position.x, position.y);
        while (next < count)
        {
            const int index = order[next];
            Item item;
            readItem(index, item);
            if (ordered && depth(item.x, item.y) < limit)
                break;
            drawObject(index, draw, game, view);
            ++next;
        }
    }

    float depth(float x, float y) const
    {
        const float dx = x - view.position.x;
        const float dy = y - view.position.y;
        return projected ? dx * view.direction.x + dy * view.direction.y : dx * dx + dy * dy;
    }

    void finish(Draw *draw, Game *game)
    {
        while (next < count)
            drawObject(order[next++], draw, game, view);
    }

    void readItem(int index, Item &out) const
    {
#ifdef ENGINE_USE_PSRAM
        ENGINE_PSRAM_READ(psramItems + (uint32_t)index * (uint32_t)sizeof(Item), &out, sizeof(Item));
#else
        out = items[index];
#endif
    }

    // Insertion sort, farthest first
    void sort()
    {
        for (int i = 1; i < count; ++i)
        {
            const int index = order[i];
            Item item;
            readItem(index, item);
            const float key = depth(item.x, item.y);
            int j = i - 1;
            while (j >= 0)
            {
                Item other;
                readItem(order[j], other);
                if (depth(other.x, other.y) < key)
                {
                    order[j + 1] = order[j];
                    --j;
                }
                else
                    break;
            }
            order[j + 1] = index;
        }
        dirty = false;
    }

    Item *items;
    int *order;
    int capacity;
    int count;
    int next;
    bool dirty;
    bool ordered;
    bool projected;
    CallbackSceneryDraw drawObject;
    Camera view;
#ifdef ENGINE_USE_PSRAM
    uint32_t psramItems;
#endif
};
