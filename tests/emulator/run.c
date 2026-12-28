/*
 * Runs a Mega Drive ROM headless in the Genesis Plus GX libretro core and
 * writes the screen and the 68000 work RAM at chosen frames.
 *
 *   run <core> <rom> <frames> <script> <output-directory>
 *
 * script: comma separated, frames counted from 1
 *   dump@<frame>                 write frame_<frame>.ppm and ram_<frame>.bin
 *   <first>-<last>:<button>      hold up, down, left, right, a, b, c or start
 *
 * The console region is fixed to NTSC US and every run is a cold boot.
 * ram_*.bin is the RAM as the core exposes it: 16-bit words in host order.
 */
#include <dlfcn.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "libretro.h"

#define MAX_ITEMS 256
#define MAX_WIDTH 1024

static struct { unsigned first, last, id; } holds[MAX_ITEMS];
static unsigned dumps[MAX_ITEMS], n_holds, n_dumps, frame;
static const char *out_dir;
static enum retro_pixel_format pixel_format = RETRO_PIXEL_FORMAT_0RGB1555;
static uint8_t screen[MAX_WIDTH * MAX_WIDTH * 3];
static unsigned width, height;

static void die(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);
    fputc('\n', stderr);
    exit(2);
}

static unsigned button(const char *name)
{
    /* Genesis Plus GX maps Mega Drive A, B, C to RetroPad Y, B, A. */
    static const struct { const char *name; unsigned id; } map[] = {
        { "up", RETRO_DEVICE_ID_JOYPAD_UP }, { "down", RETRO_DEVICE_ID_JOYPAD_DOWN },
        { "left", RETRO_DEVICE_ID_JOYPAD_LEFT }, { "right", RETRO_DEVICE_ID_JOYPAD_RIGHT },
        { "a", RETRO_DEVICE_ID_JOYPAD_Y }, { "b", RETRO_DEVICE_ID_JOYPAD_B },
        { "c", RETRO_DEVICE_ID_JOYPAD_A }, { "start", RETRO_DEVICE_ID_JOYPAD_START },
    };
    for (size_t i = 0; i < sizeof map / sizeof map[0]; i++)
        if (!strcmp(map[i].name, name))
            return map[i].id;
    die("unknown button: %s", name);
    return 0;
}

static void parse_script(char *script)
{
    for (char *item = strtok(script, ","); item; item = strtok(NULL, ",")) {
        unsigned first, last;
        char name[16];
        if (n_dumps < MAX_ITEMS && sscanf(item, "dump@%u", &first) == 1)
            dumps[n_dumps++] = first;
        else if (n_holds < MAX_ITEMS && sscanf(item, "%u-%u:%15s", &first, &last, name) == 3) {
            holds[n_holds].first = first;
            holds[n_holds].last = last;
            holds[n_holds++].id = button(name);
        } else
            die("invalid directive: %s", item);
    }
}

static bool environment(unsigned command, void *data)
{
    switch (command) {
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:
        pixel_format = *(const enum retro_pixel_format *)data;
        return true;
    case RETRO_ENVIRONMENT_GET_VARIABLE: {
        struct retro_variable *variable = data;
        if (strcmp(variable->key, "genesis_plus_gx_region_detect")) {
            /* The core reuses the structure. A stale value would be taken as the
             * setting of this option, so an unset option must be cleared. */
            variable->value = NULL;
            return false;
        }
        variable->value = "ntsc-u";
        return true;
    }
    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
    case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
        *(const char **)data = out_dir;
        return true;
    case RETRO_ENVIRONMENT_GET_CAN_DUPE:
        *(bool *)data = true;
        return true;
    default:
        return false;
    }
}

static void video(const void *data, unsigned w, unsigned h, size_t pitch)
{
    if (!data || w > MAX_WIDTH || h > MAX_WIDTH)
        return; /* a repeated frame keeps the previous image */
    width = w;
    height = h;
    for (unsigned y = 0; y < h; y++) {
        const uint8_t *row = (const uint8_t *)data + y * pitch;
        for (unsigned x = 0; x < w; x++) {
            uint8_t *out = &screen[(y * w + x) * 3];
            if (pixel_format == RETRO_PIXEL_FORMAT_XRGB8888) {
                uint32_t p = ((const uint32_t *)row)[x];
                out[0] = p >> 16; out[1] = p >> 8; out[2] = p;
            } else {
                uint16_t p = ((const uint16_t *)row)[x];
                bool rgb565 = pixel_format == RETRO_PIXEL_FORMAT_RGB565;
                out[0] = ((p >> (rgb565 ? 11 : 10)) & 0x1F) << 3;
                out[1] = rgb565 ? ((p >> 5) & 0x3F) << 2 : ((p >> 5) & 0x1F) << 3;
                out[2] = (p & 0x1F) << 3;
            }
        }
    }
}

static size_t audio_batch(const int16_t *data, size_t count) { (void)data; return count; }
static void audio(int16_t left, int16_t right) { (void)left; (void)right; }
static void input_poll(void) {}

static int16_t input_state(unsigned port, unsigned device, unsigned index, unsigned id)
{
    (void)index;
    if (port != 0 || device != RETRO_DEVICE_JOYPAD)
        return 0;
    for (unsigned i = 0; i < n_holds; i++)
        if (holds[i].id == id && frame >= holds[i].first && frame <= holds[i].last)
            return 1;
    return 0;
}

static void write_file(const char *prefix, const char *extension, const char *header,
                       const void *data, size_t size)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s_%u.%s", out_dir, prefix, frame, extension);
    FILE *file = fopen(path, "wb");
    if (!file)
        die("cannot create %s", path);
    fputs(header, file);
    if (fwrite(data, 1, size, file) != size || fclose(file))
        die("cannot write %s", path);
}

static void *symbol(void *core, const char *name)
{
    void *address = dlsym(core, name);
    if (!address)
        die("missing core symbol: %s", name);
    return address;
}

#define CORE(result, name, ...) ((result (*)(__VA_ARGS__))symbol(core, #name))

int main(int argc, char **argv)
{
    if (argc != 6)
        die("usage: %s <core> <rom> <frames> <script> <output-directory>", argv[0]);
    unsigned total = (unsigned)strtoul(argv[3], NULL, 10);
    out_dir = argv[5];
    char *script = strdup(argv[4]);
    parse_script(script);

    void *core = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!core)
        die("dlopen: %s", dlerror());
    CORE(void, retro_set_environment, retro_environment_t)(environment);
    CORE(void, retro_set_video_refresh, retro_video_refresh_t)(video);
    CORE(void, retro_set_audio_sample, retro_audio_sample_t)(audio);
    CORE(void, retro_set_audio_sample_batch, retro_audio_sample_batch_t)(audio_batch);
    CORE(void, retro_set_input_poll, retro_input_poll_t)(input_poll);
    CORE(void, retro_set_input_state, retro_input_state_t)(input_state);
    CORE(void, retro_init, void)();

    FILE *file = fopen(argv[2], "rb");
    if (!file)
        die("cannot open %s", argv[2]);
    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    rewind(file);
    void *rom = malloc((size_t)size);
    if (!rom || fread(rom, 1, (size_t)size, file) != (size_t)size)
        die("cannot read %s", argv[2]);
    fclose(file);

    struct retro_game_info game = { .path = argv[2], .data = rom, .size = (size_t)size };
    if (!CORE(bool, retro_load_game, const struct retro_game_info *)(&game))
        die("the core rejected the ROM");

    void (*run_frame)(void) = CORE(void, retro_run, void);
    void *(*memory_data)(unsigned) = CORE(void *, retro_get_memory_data, unsigned);
    size_t (*memory_size)(unsigned) = CORE(size_t, retro_get_memory_size, unsigned);

    for (frame = 1; frame <= total; frame++) {
        run_frame();
        for (unsigned i = 0; i < n_dumps; i++) {
            if (dumps[i] != frame)
                continue;
            void *ram = memory_data(RETRO_MEMORY_SYSTEM_RAM);
            if (!ram || !width)
                die("no RAM or no image at frame %u", frame);
            char header[64];
            snprintf(header, sizeof header, "P6\n%u %u\n255\n", width, height);
            write_file("frame", "ppm", header, screen, (size_t)width * height * 3);
            write_file("ram", "bin", "", ram, memory_size(RETRO_MEMORY_SYSTEM_RAM));
        }
    }
    free(rom);
    free(script);
    return 0;
}
