// originally from: https://github.com/bjsoftab4/picocalc_viewer/blob/main/jpegdec/jpegdec.c
// JPEGDEC from https://github.com/bitbank2/JPEGDEC
// modified for Picoware by @jblanked
#include "jpegdec_mp.h"
#include <limits.h>
#include "../log/log_mp.h"

#ifndef PRINT
#define PRINT(...) LOG_MESSAGE(__VA_ARGS__)
#endif

void *JPEGdummy = {readFLASH}; // to avoid compiler error

#if defined(PICOCALC) || defined(PICOCALC_ESP32_P4)
#include "../../lcd/lcd_config.h"
#elif defined(CARDPUTER) || defined(WAVESHARE_2_06) || defined(CROWPANEL_WATCH_2_01) || defined(PANCAKE) || defined(WAVESHARE_C5_3_5) || defined(V8) || defined(FLIPPER_ZERO) || defined(PICO_DUO) || defined(POOM) || defined(WAVESHARE_C6_2_06)
#include "../lcd/lcd_config.h"
#else
#include "../../../lcd/lcd_config.h"
#endif

#ifdef LCD_INCLUDE
#include LCD_INCLUDE
#endif

#if defined(CARDPUTER) || defined(PICOCALC_ESP32_P4) || defined(WAVESHARE_2_06) || defined(CROWPANEL_WATCH_2_01) || defined(PANCAKE) || defined(WAVESHARE_C5_3_5) || defined(V8) || defined(POOM) || defined(WAVESHARE_C6_2_06)
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/idf_additions.h"
#define sleep_ms(ms) vTaskDelay(pdMS_TO_TICKS(ms))
#endif

volatile uint8_t core1_running = 0; // 0: stop, 1: run, 2: done
static uint16_t disp_height, disp_width;
static int docode_result;
static uint8_t Coremode = 0;

#define CORE1_STACK_SIZE 1024
uint32_t core1_stack[CORE1_STACK_SIZE];

#define FIFO_CMD_DONE (0xffff0ff0)

uint32_t JPEG_msg_core1;

#if defined(CARDPUTER) || defined(PICOCALC_ESP32_P4) || defined(WAVESHARE_2_06) || defined(CROWPANEL_WATCH_2_01) || defined(PANCAKE) || defined(WAVESHARE_C5_3_5) || defined(V8) || defined(POOM) || defined(WAVESHARE_C6_2_06)
static TaskHandle_t s_jpeg_core1_task = NULL;
static volatile bool s_jpeg_core1_result_pending = false;
static volatile uint32_t s_jpeg_core1_result = 0;

static BaseType_t multicore_fifo_pop_timeout_us(uint32_t timeout_us, uint32_t *result)
{
    (void)timeout_us;
    if (result == NULL)
    {
        return pdFALSE;
    }
    if (s_jpeg_core1_result_pending)
    {
        *result = s_jpeg_core1_result;
        s_jpeg_core1_result_pending = false;
        return pdTRUE;
    }
    return pdFALSE;
}

static void multicore_lockout_victim_init(void)
{
}

static void tight_loop_contents(void)
{
    taskYIELD();
}

static void multicore_reset_core1(void)
{
    if (s_jpeg_core1_task != NULL)
    {
        vTaskDelete(s_jpeg_core1_task);
        s_jpeg_core1_task = NULL;
    }
    s_jpeg_core1_result_pending = false;
    core1_running = 0;
}

typedef void (*jpeg_core1_entry_t)(void);

static void jpeg_core1_task_entry(void *arg)
{
    jpeg_core1_entry_t entry = (jpeg_core1_entry_t)arg;
    if (entry != NULL)
    {
        entry();
    }
    s_jpeg_core1_task = NULL;
    vTaskDelete(NULL);
}

static void multicore_launch_core1_with_stack(void (*entry)(void), uint32_t *stack, uint32_t stack_words)
{
    (void)stack;
    if (entry == NULL)
    {
        return;
    }

    const uint32_t stack_bytes = stack_words * sizeof(uint32_t);
#if defined(CONFIG_FREERTOS_UNICORE)
    const BaseType_t target_core = tskNO_AFFINITY;
#else
    const BaseType_t target_core = 1;
#endif

    if (xTaskCreatePinnedToCore(
            jpeg_core1_task_entry,
            "jpeg_core1",
            stack_bytes,
            (void *)entry,
            tskIDLE_PRIORITY + 1,
            &s_jpeg_core1_task,
            target_core) != pdPASS)
    {
        s_jpeg_core1_task = NULL;
        core1_running = 0;
    }
}
#endif

// decode_split runs with multicore
#define FBUFFER_MAX (2)
#define INVALID_MESSAGE (0xffffffff)
volatile struct st_filebuffer
{
    int32_t pos;
    int32_t size; // if size == 0, this buffer is useless
    uint8_t *pbuf;
} JPEG_fbuffer[FBUFFER_MAX];

volatile uint32_t core_message_box;
volatile uint32_t core_message_box2;
volatile uint32_t core_message_box3;

int core1_decode_is_busy();

/* callback funtion from JPEGDEC */
static int JPEGDraw(JPEGDRAW *pDraw)
{
#if defined(LCD_MP_BLIT_16BIT)
    LCD_MP_BLIT_16BIT(pDraw->x, pDraw->y, pDraw->iWidth, pDraw->iHeight, pDraw->pPixels);
#else
    (void)pDraw;
#endif
    return 1;
}

static int JPEGDrawx2(JPEGDRAW *pDraw)
{
    return 1;
}

static void jpeg_param_init(JPEGIMAGE *pJpeg, int iDataSize, uint8_t *pData, JPEG_DRAW_CALLBACK func)
{
#if defined(LCD_MP_WIDTH) && defined(LCD_MP_HEIGHT)
    disp_width = LCD_MP_WIDTH;
    disp_height = LCD_MP_HEIGHT;
#endif
    memset((void *)pJpeg, 0, sizeof(JPEGIMAGE));
    pJpeg->ucMemType = JPEG_MEM_RAM;
    pJpeg->pfnRead = readRAM;
    pJpeg->pfnSeek = seekMem;
    pJpeg->pfnDraw = func;
    pJpeg->pfnOpen = NULL;
    pJpeg->pfnClose = NULL;
    pJpeg->pUser = NULL;
    pJpeg->iError = 1111;
    pJpeg->JPEGFile.iSize = iDataSize;
    pJpeg->JPEGFile.pData = pData;
    pJpeg->ucPixelType = RGB565_LITTLE_ENDIAN;
    pJpeg->iMaxMCUs = 1000; // set to an unnaturally high value to start
}

int core1_decode_is_busy()
{
    uint32_t result;
    if (core1_running == 1)
    {
        return 1;
    }
    result = 0;
    if (multicore_fifo_pop_timeout_us(100, &result))
    {
        JPEG_msg_core1 = result;
    }
    return 0;
}

static int decode_core1_prepare(JPEGIMAGE *image, int drawmode, int iDataSize, uint8_t *pData, JPEG_DRAW_CALLBACK func)
{
    int result;
    jpeg_param_init(image, iDataSize, pData, func);
    result = JPEGInit(image);
    if (result == 1)
    {
        image->iOptions = JPEG_USES_DMA;
        JPEG_setCropArea(image, 0, 0, disp_width, disp_height);
    }
    return result;
}

uint32_t get_message_box()
{
    return core_message_box;
}

void set_message_box(uint32_t msg)
{
    core_message_box = msg;
}

uint32_t get_message_box2()
{
    return core_message_box2;
}

void set_message_box2(uint32_t msg)
{
    core_message_box2 = msg;
}

uint32_t get_message_box3()
{
    return core_message_box3;
}

void set_message_box3(uint32_t msg)
{
    core_message_box3 = msg;
}

static void init_fbuffer()
{
    int i;
    for (i = 0; i < FBUFFER_MAX; i++)
    {
        JPEG_fbuffer[i].size = 0;
    }
    set_message_box(INVALID_MESSAGE);
}

static void set_fbuffer(uint32_t bufnum, uint32_t pos, uint8_t *pbuf, uint32_t size)
{
    if (bufnum < FBUFFER_MAX)
    {
        JPEG_fbuffer[bufnum].pos = pos;
        JPEG_fbuffer[bufnum].pbuf = pbuf;
        JPEG_fbuffer[bufnum].size = size; // set size at last
    }
}

static int testAndSetBuffer(int32_t *p_iPos, int32_t *p_iLen, uint8_t **p_dstBuf)
{
    int i;
    int retc = -1;
    int32_t bufPos, bufLen;
    int32_t iPos = *p_iPos, iLen = *p_iLen;
    uint8_t *dstBuf = *p_dstBuf;

    for (i = 0; i < FBUFFER_MAX; i++)
    {
        if (JPEG_fbuffer[i].size == 0)
        {
            continue;
        }
        bufPos = JPEG_fbuffer[i].pos;
        bufLen = JPEG_fbuffer[i].size;
        if (bufPos <= iPos)
        {
            if (iPos + iLen <= bufPos + bufLen)
            {
                memcpy(dstBuf, JPEG_fbuffer[i].pbuf + (iPos - bufPos), iLen);
                *p_dstBuf += iLen;
                iPos += iLen;
                iLen = 0;
                *p_iPos = iPos;
                *p_iLen = iLen;
                retc = i; // normal end
                return retc;
            }
            if (iPos < bufPos + bufLen)
            { // found 1st part
                int32_t size_1st = bufPos + bufLen - iPos;
                memcpy(dstBuf, JPEG_fbuffer[i].pbuf + (iPos - bufPos), size_1st);
                dstBuf += size_1st;
                iPos += size_1st;
                iLen -= size_1st;
                JPEG_fbuffer[i].size = 0; // buffer i is empty
                *p_dstBuf = dstBuf;
                *p_iPos = iPos; // set new iPos, iLen
                *p_iLen = iLen;
                retc = 0x200 | i; // i is empty and need reading
                return retc;
            }
        }
    }
    return retc;
}

static int32_t readRAM_split(JPEGFILE *pFile, uint8_t *pBuf, int32_t iLen)
{
    int rc;
    int iBytesRead;
    int32_t iPos = pFile->iPos;
    int32_t iLen_sav = iLen;

    do
    {
        rc = testAndSetBuffer(&iPos, &iLen, &pBuf);
        if (rc < 0)
        {
            set_message_box3(-1);
            set_message_box2(iLen);
            set_message_box(iPos);
            sleep_ms(0);
            continue;
        }
        if ((rc & 0x200) != 0)
        { // copied only 1st part
            set_message_box3(rc);
            set_message_box2(iLen); // request new buffer
            set_message_box(iPos);
            sleep_ms(0);
            rc = -1;
            continue;
        }
    } while (rc < 0);

    // return used buffer, or inform buffer empty
    set_message_box3(rc);
    set_message_box2(0); // inform next iPos
    set_message_box(iPos);
    iBytesRead = iLen_sav;
    pFile->iPos += iLen_sav;
    return iBytesRead;
}

static int32_t seekMem_split(JPEGFILE *pFile, int32_t iPosition)
{
    if (iPosition < 0)
    {
        iPosition = 0;
    }
    else if (iPosition >= pFile->iSize)
    {
        iPosition = pFile->iSize - 1;
    }
    pFile->iPos = iPosition;
    return iPosition;
}

static void jpeg_param_init_split(JPEGIMAGE *pJpeg, int iDataSize, uint8_t *pData, JPEG_DRAW_CALLBACK func)
{
    jpeg_param_init(pJpeg, iDataSize, pData, func);
    pJpeg->pfnRead = readRAM_split;
    pJpeg->pfnSeek = seekMem_split;
}
JPEGIMAGE *g_context = NULL;
static void decode_core1_split()
{
    multicore_lockout_victim_init();
    core1_running = 1;
    docode_result = DecodeJPEG(g_context);
    g_context = NULL;
    JPEG_msg_core1 = (uint32_t)docode_result;
#if defined(CARDPUTER) || defined(PICOCALC_ESP32_P4) || defined(CROWPANEL_WATCH_2_01) || defined(PANCAKE) || defined(WAVESHARE_C5_3_5) || defined(V8) || defined(POOM)
    s_jpeg_core1_result = JPEG_msg_core1;
    s_jpeg_core1_result_pending = true;
#endif
    core1_running = 2;
}

void *jpegdec_context_alloc(void)
{
    return m_malloc_maybe(sizeof(JPEGIMAGE));
}

void jpegdec_context_free(void *context)
{
    m_free(context);
}

bool jpegdec_decode_buffer_with_context(void *context, const uint8_t *data, size_t size, int x, int y, int options)
{
    if (context == NULL || data == NULL || size == 0 || size > (size_t)INT_MAX)
    {
        return false;
    }

    while (core1_decode_is_busy())
    {
        tight_loop_contents();
    }

    JPEGIMAGE *jpeg_context = (JPEGIMAGE *)context;
    bool decoded = false;
    if (decode_core1_prepare(jpeg_context, 0, (int)size, (uint8_t *)data, JPEGDraw) == 1)
    {
        jpeg_context->iXOffset = x;
        jpeg_context->iYOffset = y;
        jpeg_context->iOptions = options;
        decoded = DecodeJPEG(jpeg_context) == 1;
    }
    return decoded;
}

bool jpegdec_decode_buffer(const uint8_t *data, size_t size, int x, int y, int options)
{
    if (data == NULL || size == 0 || size > (size_t)INT_MAX)
    {
        return false;
    }

    void *context = jpegdec_context_alloc();
    if (!context)
    {
        return false;
    }

    bool decoded = jpegdec_decode_buffer_with_context(context, data, size, x, y, options);
    jpegdec_context_free(context);
    return decoded;
}

//--- mp functions

const mp_obj_type_t jpegdec_mp_type;

void jpegdec_mp_print(const mp_print_t *print, mp_obj_t self_in, mp_print_kind_t kind)
{
    (void)kind;
    jpegdec_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    mp_print_str(print, "JPEGDecoder(initialized=");
    mp_print_str(print, self->initialized ? "True" : "False");
    mp_print_str(print, ")");
}

mp_obj_t jpegdec_mp_make_new(const mp_obj_type_t *type, size_t n_args, size_t n_kw, const mp_obj_t *args)
{
    jpegdec_mp_obj_t *self = mp_obj_malloc_with_finaliser(jpegdec_mp_obj_t, &jpegdec_mp_type);
    self->base.type = &jpegdec_mp_type;
    self->freed = false;
    self->initialized = false;
    self->context = (JPEGIMAGE *)m_malloc_maybe(sizeof(JPEGIMAGE));
    if (self->context == NULL)
    {
        mp_raise_msg(&mp_type_MemoryError, MP_ERROR_TEXT("Failed to allocate JPEGIMAGE context"));
    }
    return MP_OBJ_FROM_PTR(self);
}

mp_obj_t jpegdec_mp_del(mp_obj_t self_in)
{
    jpegdec_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (self && !self->freed)
    {
        m_free(self->context);
        self->context = NULL;
        self->freed = true;
        self->initialized = false;
    }
    return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(jpegdec_mp_del_obj, jpegdec_mp_del);

void jpegdec_mp_attr(mp_obj_t self_in, qstr attribute, mp_obj_t *destination)
{
    jpegdec_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    if (destination[0] == MP_OBJ_NULL)
    {
        if (attribute == MP_QSTR_initialized)
        {
            destination[0] = mp_obj_new_bool(self->initialized);
        }
        else if (attribute == MP_QSTR_context)
        {
            mp_obj_t tuple[8]; // position_x, position_y, width, height, crop_x, crop_y, crop_width, crop_height
            if (self->initialized && self->context != NULL)
            {
                tuple[0] = mp_obj_new_int(self->context->iXOffset);
                tuple[1] = mp_obj_new_int(self->context->iYOffset);
                tuple[2] = mp_obj_new_int(self->context->iWidth);
                tuple[3] = mp_obj_new_int(self->context->iHeight);
                tuple[4] = mp_obj_new_int(self->context->iCropX);
                tuple[5] = mp_obj_new_int(self->context->iCropY);
                tuple[6] = mp_obj_new_int(self->context->iCropCX);
                tuple[7] = mp_obj_new_int(self->context->iCropCY);
            }
            else
            {
                for (int i = 0; i < 8; i++)
                {
                    tuple[i] = mp_obj_new_int(0);
                }
            }
            destination[0] = mp_obj_new_tuple(8, tuple);
        }
        else if (attribute == MP_QSTR___del__)
        {
            destination[0] = MP_OBJ_FROM_PTR(&jpegdec_mp_del_obj);
            destination[1] = self_in;
        }
        else
        {
            destination[1] = MP_OBJ_SENTINEL;
        }
    }
}
mp_obj_t jpegdec_decode(mp_obj_t self_in, mp_obj_t data)
{
    jpegdec_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    mp_buffer_info_t inbuf;
    mp_get_buffer_raise(data, &inbuf, MP_BUFFER_READ);

    mp_obj_t res[3];
    res[0] = mp_const_false;
    res[1] = mp_obj_new_int(0);
    res[2] = mp_obj_new_int(0);

    if (decode_core1_prepare(self->context, 0, inbuf.len, (uint8_t *)inbuf.buf, JPEGDraw) == 1)
    {
        self->initialized = true;
        if (DecodeJPEG(self->context) == 1)
        {
            res[0] = mp_const_true;
            res[1] = mp_obj_new_int(self->context->iWidth);
            res[2] = mp_obj_new_int(self->context->iHeight);
        }
    }
    return mp_obj_new_tuple(3, res);
}
static MP_DEFINE_CONST_FUN_OBJ_2(jpegdec_decode_obj, jpegdec_decode);

mp_obj_t jpegdec_decodex2(size_t n_args, const mp_obj_t *args)
{
    jpegdec_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    mp_buffer_info_t inbuf;
    mp_get_buffer_raise(args[1], &inbuf, MP_BUFFER_READ);
    jpeg_param_init(self->context, inbuf.len, (uint8_t *)inbuf.buf, JPEGDrawx2);
    self->initialized = true;
    mp_obj_t res[3];
    res[0] = mp_const_false;
    res[1] = mp_obj_new_int(0);
    res[2] = mp_obj_new_int(0);

    if (JPEGInit(self->context) == 1)
    {
        self->context->iOptions = JPEG_USES_DMA;
        JPEG_setCropArea(self->context, 0, 0, disp_width / 2, disp_height / 2);
        if (DecodeJPEG(self->context) == 1)
        {
            res[0] = mp_const_true;
            res[1] = mp_obj_new_int(self->context->iWidth);
            res[2] = mp_obj_new_int(self->context->iHeight);
        }
    }
    return mp_obj_new_tuple(3, res);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(jpegdec_decodex2_obj, 2, 2, jpegdec_decodex2);

mp_obj_t jpegdec_decode_core_stat(mp_obj_t self_in)
{
    jpegdec_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    return mp_obj_new_int(self->initialized ? (int)core1_running : -1);
}
static MP_DEFINE_CONST_FUN_OBJ_1(jpegdec_decode_core_stat_obj, jpegdec_decode_core_stat);

mp_obj_t jpegdec_decode_core_wait(size_t n_args, const mp_obj_t *args)
{
    int result = 1;
    int res1 = 0;
    int res2 = 0;
    int timeout;
    if (n_args == 2)
    { // force stop
        timeout = mp_obj_get_int(args[1]);
    }
    else
    {
        timeout = 1000;
    }
    for (; timeout >= 0; timeout--)
    {
        if (core1_decode_is_busy() == 0)
        {
            break;
        }
        sleep_ms(1);
    }
    if (timeout < 0)
    {
        if (Coremode == 1)
        {
            multicore_reset_core1();
            Coremode = 0;
            core1_running = 0;
            result = 0;
        }
    }
    if (core1_running == 2)
    {
        result = docode_result;
        Coremode = 0;
        core1_running = 0;
    }
    int res3 = (int)core1_running;
    mp_obj_t res[4] = {
        mp_obj_new_bool(result == 1),
        mp_obj_new_int(res1),
        mp_obj_new_int(res2),
        mp_obj_new_int(res3),
    };

    return mp_obj_new_tuple(4, res);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(jpegdec_decode_core_wait_obj, 1, 2, jpegdec_decode_core_wait);

// decode_opt runs with multicore
mp_obj_t jpegdec_decode_opt(size_t n_args, const mp_obj_t *args)
{
    jpegdec_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    mp_buffer_info_t inbuf;
    mp_get_buffer_raise(args[1], &inbuf, MP_BUFFER_READ);

    int ofst_x = 0, ofst_y = 0, clip_x = 0, clip_y = 0, clip_w = disp_width, clip_h = disp_height;
    int ioption = 0;
    // get tuple
    mp_obj_t *tuple_data = NULL;
    size_t tuple_len = 0;
    if (n_args >= 3)
    {
        mp_obj_tuple_get(args[2], &tuple_len, &tuple_data);
        if (tuple_len >= 2)
        {
            ofst_x = mp_obj_get_int(tuple_data[0]);
            ofst_y = mp_obj_get_int(tuple_data[1]);
        }
    }
    if (n_args >= 4)
    {
        mp_obj_tuple_get(args[3], &tuple_len, &tuple_data);
        if (tuple_len >= 4)
        {
            clip_x = mp_obj_get_int(tuple_data[0]);
            clip_y = mp_obj_get_int(tuple_data[1]);
            clip_w = mp_obj_get_int(tuple_data[2]);
            clip_h = mp_obj_get_int(tuple_data[3]);
        }
    }
    if (n_args >= 5)
    {
        ioption = mp_obj_get_int(args[4]);
    }

    mp_obj_t res[3];
    res[0] = mp_const_false;
    res[1] = mp_obj_new_int(0);
    res[2] = mp_obj_new_int(0);

    jpeg_param_init(self->context, inbuf.len, (uint8_t *)inbuf.buf, JPEGDraw);
    self->initialized = true;
    if (JPEGInit(self->context) == 1)
    {
        self->context->iXOffset = ofst_x;
        self->context->iYOffset = ofst_y;
        self->context->iOptions = ioption | JPEG_USES_DMA;
        JPEG_setCropArea(self->context, clip_x, clip_y, clip_w, clip_h);
        if (DecodeJPEG(self->context) == 1)
        {
            res[0] = mp_const_true;
            res[1] = mp_obj_new_int(self->context->iWidth);
            res[2] = mp_obj_new_int(self->context->iHeight);
        }
    }
    return mp_obj_new_tuple(3, res);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(jpegdec_decode_opt_obj, 2, 5, jpegdec_decode_opt);

mp_obj_t jpegdec_decode_split(size_t n_args, const mp_obj_t *args)
{
    // args[0] self, args[1] filesize, args[2] buf, [ args[3] ofset, args[4] clip, args[5] option ]
    jpegdec_mp_obj_t *self = MP_OBJ_TO_PTR(args[0]);
    int result = 0;
    int result0 = -1;

    mp_obj_t *tuple_data = NULL;
    size_t tuple_len = 0;

    while (core1_decode_is_busy())
    {
        tight_loop_contents();
    }
    if (core1_running == 2)
    {
        result0 = docode_result;
        core1_running = 0;
    }

    init_fbuffer();
    mp_buffer_info_t inbuf;
    mp_get_buffer_raise(args[2], &inbuf, MP_BUFFER_READ);
    set_fbuffer(0, 0, (uint8_t *)inbuf.buf, inbuf.len);

    bool f_clip = false;
    int ofst_x = 0, ofst_y = 0, clip_x, clip_y, clip_w, clip_h;
    int ioption = 0;
    // get tuple
    if (n_args >= 4)
    {
        if (args[3] != mp_const_none)
        {
            mp_obj_tuple_get(args[3], &tuple_len, &tuple_data);
            if (tuple_len >= 2)
            {
                ofst_x = mp_obj_get_int(tuple_data[0]);
                ofst_y = mp_obj_get_int(tuple_data[1]);
            }
        }
    }
    if (n_args >= 5)
    {
        if (args[4] != mp_const_none)
        {
            mp_obj_tuple_get(args[4], &tuple_len, &tuple_data);
            if (tuple_len >= 4)
            {
                f_clip = true;
                clip_x = mp_obj_get_int(tuple_data[0]);
                clip_y = mp_obj_get_int(tuple_data[1]);
                clip_w = mp_obj_get_int(tuple_data[2]);
                clip_h = mp_obj_get_int(tuple_data[3]);
            }
        }
    }
    if (n_args >= 6)
    {
        ioption = mp_obj_get_int(args[5]);
    }

    jpeg_param_init_split(self->context, mp_obj_get_int(args[1]), inbuf.buf, JPEGDraw);
    self->initialized = true;
    result = JPEGInit(self->context);
    if (result == 1)
    {
        Coremode = 1;
        self->context->iXOffset = ofst_x;
        self->context->iYOffset = ofst_y;
        self->context->iOptions = ioption | JPEG_USES_DMA;
        if (f_clip)
        {
            JPEG_setCropArea(self->context, clip_x, clip_y, clip_w, clip_h);
        }

        multicore_reset_core1();
        g_context = self->context;
        multicore_launch_core1_with_stack(decode_core1_split, core1_stack, CORE1_STACK_SIZE);
    }
    else
    {
        Coremode = 0;
    }

    mp_obj_t res[4] = {
        mp_obj_new_bool(result == 1),
        mp_obj_new_int(self->context->iWidth),
        mp_obj_new_int(self->context->iHeight),
        mp_obj_new_bool(result0 == 1)};

    return mp_obj_new_tuple(4, res);
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(jpegdec_decode_split_obj, 3, 6, jpegdec_decode_split);

mp_obj_t jpegdec_decode_split_buffer(size_t n_args, const mp_obj_t *args)
{
    // self, buffer num, filepointer, buffer
    const int bufnum = mp_obj_get_int(args[1]);

    if (bufnum >= FBUFFER_MAX)
    {
        PRINT("Invalid buffer number: %d\n", bufnum);
        return mp_const_false;
    }

    mp_buffer_info_t inbuf;
    mp_get_buffer_raise(args[3], &inbuf, MP_BUFFER_READ);
    set_fbuffer(bufnum, mp_obj_get_int(args[2]), (uint8_t *)inbuf.buf, inbuf.len);
    return mp_const_true;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(jpegdec_decode_split_buffer_obj, 4, 4, jpegdec_decode_split_buffer);

mp_obj_t jpegdec_decode_split_wait(mp_obj_t self_in)
{
    jpegdec_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    mp_obj_t res[4];
    if (!self->initialized)
    {
        res[0] = mp_obj_new_int(-1);
        res[1] = mp_obj_new_int(0);
        res[2] = mp_obj_new_int(0);
        res[3] = mp_obj_new_int(0);
        return mp_obj_new_tuple(4, res);
    }
    int result = 1;
    int res1 = INVALID_MESSAGE;
    int res2 = 0;
    int res3 = 0;
    if (core1_running == 1)
    { // core1 is running
        result = 0;
        res1 = get_message_box();
        res2 = get_message_box2();
        res3 = get_message_box3();
        if (res1 != INVALID_MESSAGE)
        {
            set_message_box(INVALID_MESSAGE);
        }
    }
    else if (core1_running == 2)
    {                               // core1 done
        res2 = (int)JPEG_msg_core1; // core1 result
        res1 = docode_result;
        core1_running = 0;
    }
    res[0] = mp_obj_new_int(result); // 0: running, 1: done
    res[1] = mp_obj_new_int(res1);   // if result==0 : message_box(required filepointer)
                                     // if result==1 : core1 decode result
    res[2] = mp_obj_new_int(res2);   // if result==0 : message_box(required datasize)
    res[3] = mp_obj_new_int(res3);   // if result==0 : message_box(index information)
    return mp_obj_new_tuple(4, res);
}
static MP_DEFINE_CONST_FUN_OBJ_1(jpegdec_decode_split_wait_obj, jpegdec_decode_split_wait);

mp_obj_t jpegdec_getinfo(mp_obj_t self_in, mp_obj_t data)
{
    jpegdec_mp_obj_t *self = MP_OBJ_TO_PTR(self_in);
    int result = self->initialized ? 1 : 0;

    mp_buffer_info_t inbuf;
    mp_get_buffer_raise(data, &inbuf, MP_BUFFER_READ);
    int iDataSize = inbuf.len;
    uint8_t *pData = (uint8_t *)inbuf.buf;
    while (core1_decode_is_busy())
    {
        tight_loop_contents();
    }

    jpeg_param_init(self->context, iDataSize, pData, JPEGDraw);
    self->initialized = true;
    result = JPEGInit(self->context);
    mp_obj_t res[3] = {
        mp_obj_new_bool(result == 1),
        mp_obj_new_int(self->context->iWidth),
        mp_obj_new_int(self->context->iHeight)};
    return mp_obj_new_tuple(3, res);
}
static MP_DEFINE_CONST_FUN_OBJ_2(jpegdec_getinfo_obj, jpegdec_getinfo);

static const mp_rom_map_elem_t jpegdec_locals_dict_table[] = {
    {MP_ROM_QSTR(MP_QSTR_decode), MP_ROM_PTR(&jpegdec_decode_obj)},
    {MP_ROM_QSTR(MP_QSTR_decodex2), MP_ROM_PTR(&jpegdec_decodex2_obj)},
    {MP_ROM_QSTR(MP_QSTR_decode_core_stat), MP_ROM_PTR(&jpegdec_decode_core_stat_obj)},
    {MP_ROM_QSTR(MP_QSTR_decode_core_wait), MP_ROM_PTR(&jpegdec_decode_core_wait_obj)},
    {MP_ROM_QSTR(MP_QSTR_decode_opt), MP_ROM_PTR(&jpegdec_decode_opt_obj)},
    {MP_ROM_QSTR(MP_QSTR_decode_split), MP_ROM_PTR(&jpegdec_decode_split_obj)},
    {MP_ROM_QSTR(MP_QSTR_decode_split_wait), MP_ROM_PTR(&jpegdec_decode_split_wait_obj)},
    {MP_ROM_QSTR(MP_QSTR_decode_split_buffer), MP_ROM_PTR(&jpegdec_decode_split_buffer_obj)},
    {MP_ROM_QSTR(MP_QSTR_getinfo), MP_ROM_PTR(&jpegdec_getinfo_obj)},
};
static MP_DEFINE_CONST_DICT(jpegdec_locals_dict, jpegdec_locals_dict_table);

MP_DEFINE_CONST_OBJ_TYPE(
    jpegdec_mp_type,
    MP_QSTR_JPEGDecoder,
    MP_TYPE_FLAG_HAS_SPECIAL_ACCESSORS,
    print, jpegdec_mp_print,
    make_new, jpegdec_mp_make_new,
    attr, jpegdec_mp_attr,
    locals_dict, &jpegdec_locals_dict);

static const mp_rom_map_elem_t jpegdec_globals_table[] = {
    {MP_ROM_QSTR(MP_QSTR___name__), MP_ROM_QSTR(MP_QSTR_jpegdec)},
    {MP_ROM_QSTR(MP_QSTR_JPEGDecoder), MP_ROM_PTR(&jpegdec_mp_type)},
};
static MP_DEFINE_CONST_DICT(jpegdec_globals, jpegdec_globals_table);

const mp_obj_module_t jpegdec_cmodule = {
    .base = {&mp_type_module},
    .globals = (mp_obj_dict_t *)&jpegdec_globals,
};

MP_REGISTER_MODULE(MP_QSTR_jpegdec, jpegdec_cmodule);
