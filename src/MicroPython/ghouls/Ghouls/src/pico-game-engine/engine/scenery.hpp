#pragma once
#include "callback.hpp"
#include "camera.hpp"
#include "vector.hpp"
#include "../engine_config.hpp"

#if defined(ENGINE_USE_PSRAM) && defined(ENGINE_SPRITE3D_PSRAM_DEFAULT) && ENGINE_SPRITE3D_PSRAM_DEFAULT != 0
#define SCENERY_PSRAM_ALLOWED 1
#endif

#include ENGINE_MEM_INCLUDE

#ifdef SCENERY_PSRAM_ALLOWED
#include "triangle_psram.hpp"
#endif

class Scenery
{
public:
    Scenery()
        : items(nullptr),
          order(nullptr),
          sortDepths(nullptr),
          capacity(0),
          count(0),
          next(0),
          dirty(false),
          ordered(false),
          projected(false),
          drawObject(),
          view()
#ifdef SCENERY_PSRAM_ALLOWED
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
        if (count >= capacity || !order)
            return false;
#ifdef SCENERY_PSRAM_ALLOWED
        if (psramItems == TrianglePSRAM::INVALID)
            return false;
        const Item item = {x, y};
        ENGINE_PSRAM_WRITE(psramItems + (uint32_t)count * (uint32_t)sizeof(Item), &item, sizeof(Item));
#else
        if (!items)
            return false;
        items[count].x = x;
        items[count].y = y;
#endif
        order[count] = count;
        ++count;
        dirty = true;
        return true;
    }

    void clear() { count = 0; }

    int getCount() const { return count; }

    void release()
    {
#ifdef SCENERY_PSRAM_ALLOWED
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
        if (sortDepths)
            ENGINE_MEM_FREE(sortDepths);
        sortDepths = nullptr;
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
        float *newSortDepths = (float *)ENGINE_MEM_MALLOC(
            (size_t)size * sizeof(float));
        if (!newSortDepths)
        {
            ENGINE_MEM_FREE(newOrder);
            return false;
        }
#ifdef SCENERY_PSRAM_ALLOWED
        if (size <= 0 || (uint32_t)size > 0xFFFFFFFFu / sizeof(Item))
        {
            ENGINE_MEM_FREE(newOrder);
            ENGINE_MEM_FREE(newSortDepths);
            return false;
        }
        const uint32_t address = TrianglePSRAM::reserveBytes((uint32_t)size * (uint32_t)sizeof(Item));
        if (address == TrianglePSRAM::INVALID)
        {
            ENGINE_MEM_FREE(newOrder);
            ENGINE_MEM_FREE(newSortDepths);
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
        if (psramItems == TrianglePSRAM::INVALID)
            TrianglePSRAM::retain();
        psramItems = address;
#else
        Item *newItems = (Item *)ENGINE_MEM_MALLOC(size * sizeof(Item));
        if (!newItems)
        {
            ENGINE_MEM_FREE(newOrder);
            ENGINE_MEM_FREE(newSortDepths);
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
        ENGINE_MEM_FREE(sortDepths);
        sortDepths = newSortDepths;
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
#ifdef SCENERY_PSRAM_ALLOWED
        if (psramItems == TrianglePSRAM::INVALID)
        {
            out.x = 0.0f;
            out.y = 0.0f;
            return;
        }
        ENGINE_PSRAM_READ(psramItems + (uint32_t)index * (uint32_t)sizeof(Item), &out, sizeof(Item));
#else
        out = items[index];
#endif
    }

    // Heap sort, farthest first. Cache PSRAM-backed item depths before sorting.
    void sort()
    {
        for (int i = 0; i < count; ++i)
        {
            Item item;
            readItem(i, item);
            sortDepths[i] = depth(item.x, item.y);
        }

        const auto less = [this](int left, int right)
        {
            return sortDepths[left] < sortDepths[right] ||
                   (sortDepths[left] == sortDepths[right] && left > right);
        };
        const auto siftDown = [this, &less](int root, int end)
        {
            while (root * 2 + 1 < end)
            {
                int child = root * 2 + 1;
                if (child + 1 < end && less(order[child + 1], order[child]))
                    ++child;
                if (!less(order[child], order[root]))
                    break;

                const int item = order[root];
                order[root] = order[child];
                order[child] = item;
                root = child;
            }
        };

        for (int root = count / 2; root > 0; --root)
            siftDown(root - 1, count);
        for (int end = count; end > 1; --end)
        {
            const int item = order[0];
            order[0] = order[end - 1];
            order[end - 1] = item;
            siftDown(0, end - 1);
        }
        dirty = false;
    }

    Item *items;
    int *order;
    float *sortDepths;
    int capacity;
    int count;
    int next;
    bool dirty;
    bool ordered;
    bool projected;
    CallbackSceneryDraw drawObject;
    Camera view;
#ifdef SCENERY_PSRAM_ALLOWED
    uint32_t psramItems;
#endif
};
