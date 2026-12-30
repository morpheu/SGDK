/*
 * Runs a Mega Drive ROM headless in the Genesis Plus GX libretro core and
 * writes the screen and the 68000 work RAM at chosen frames.
 *
 *   run <core> <rom> <frames> <script> <output-directory>
 *
 * script: comma separated, frames counted from 1
 *   dump@<frame>                 write frame_<frame>.ppm and ram_<frame>.bin
 *   audio                        write audio.raw (16 bit stereo, host order),
 *                                audio.rate and audio.frames, the number of
 *                                stereo samples at the end of each frame
 *   port<1|2>=<device>           pad3, pad6, mouse, teamplayer3, teamplayer6 or
 *                                wayplay6 (both ports, give it as port1). Applied
 *                                in order. The core reads the pad type of player
 *                                n from slot n, while a multitap on port 2 sets
 *                                slots 5 to 8: see the cases that mix them.
 *                                menacer and justifiers are always on port 2.
 *   <first>-<last>:[<n>.]<input> hold an input of player n (default 1): up, down,
 *                                left, right, a, b, c, start, x, y, z, mode, or
 *                                for a mouse: mleft, mright, mx (moves right),
 *                                for a light gun: trigger, auxa, auxb, gunstart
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

#define MAX_ITEMS 512
#define MAX_WIDTH 1024

static struct { unsigned first, last, player, device, id; } holds[MAX_ITEMS];
static struct { unsigned port, id; } devices[8];
static unsigned n_devices;
static unsigned dumps[MAX_ITEMS], n_holds, n_dumps, frame;
static const char *out_dir;
static enum retro_pixel_format pixel_format = RETRO_PIXEL_FORMAT_0RGB1555;
static uint8_t screen[MAX_WIDTH * MAX_WIDTH * 3];
static unsigned width, height;
static FILE *audio_file;
static int want_audio;
static size_t audio_samples;

static void die(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);
    fputc('\n', stderr);
    exit(2);
}

/* Device numbers of Genesis Plus GX (libretro.c). */
static unsigned controller(const char *name)
{
    static const struct { const char *name; unsigned id; } map[] = {
        { "pad3", RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_JOYPAD, 0) },
        { "pad6", RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_JOYPAD, 1) },
        { "wayplay6", RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_JOYPAD, 4) },
        { "teamplayer3", RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_JOYPAD, 5) },
        { "teamplayer6", RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_JOYPAD, 6) },
        { "mouse", RETRO_DEVICE_MOUSE },
        { "menacer", RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_LIGHTGUN, 1) },
        { "justifiers", RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_LIGHTGUN, 2) },
    };
    for (size_t i = 0; i < sizeof map / sizeof map[0]; i++)
        if (!strcmp(map[i].name, name))
            return map[i].id;
    die("unknown device: %s", name);
    return 0;
}

static void input_name(const char *name, unsigned *device, unsigned *id)
{
    /* Genesis Plus GX maps Mega Drive A, B, C, X, Y, Z, Mode to RetroPad
     * Y, B, A, L, X, R, Select. */
    static const struct { const char *name; unsigned device, id; } map[] = {
#define PAD(name, id) { name, RETRO_DEVICE_JOYPAD, RETRO_DEVICE_ID_JOYPAD_##id }
        PAD("up", UP), PAD("down", DOWN), PAD("left", LEFT), PAD("right", RIGHT),
        PAD("a", Y), PAD("b", B), PAD("c", A), PAD("start", START),
        PAD("x", L), PAD("y", X), PAD("z", R), PAD("mode", SELECT),
        { "mleft", RETRO_DEVICE_MOUSE, RETRO_DEVICE_ID_MOUSE_LEFT },
        { "mright", RETRO_DEVICE_MOUSE, RETRO_DEVICE_ID_MOUSE_RIGHT },
        { "mx", RETRO_DEVICE_MOUSE, RETRO_DEVICE_ID_MOUSE_X },
#define GUN(name, id) { name, RETRO_DEVICE_LIGHTGUN, RETRO_DEVICE_ID_LIGHTGUN_##id }
        GUN("trigger", TRIGGER), GUN("auxa", AUX_A), GUN("auxb", AUX_B), GUN("gunstart", START),
    };
    for (size_t i = 0; i < sizeof map / sizeof map[0]; i++)
        if (!strcmp(map[i].name, name)) {
            *device = map[i].device;
            *id = map[i].id;
            return;
        }
    die("unknown input: %s", name);
}

static void parse_script(char *script)
{
    for (char *item = strtok(script, ","); item; item = strtok(NULL, ",")) {
        unsigned first, last, player = 1, port;
        char name[16];
        if (!strcmp(item, "audio"))
            want_audio = 1;
        else if (n_dumps < MAX_ITEMS && sscanf(item, "dump@%u", &first) == 1)
            dumps[n_dumps++] = first;
        else if (n_devices < 8 && sscanf(item, "port%u=%15s", &port, name) == 2
                 && port >= 1 && port <= 2) {
            devices[n_devices].port = port - 1;
            devices[n_devices++].id = controller(name);
        }
        else if (n_holds < MAX_ITEMS
                 && (sscanf(item, "%u-%u:%u.%15s", &first, &last, &player, name) == 4
                     || sscanf(item, "%u-%u:%15s", &first, &last, name) == 3)) {
            holds[n_holds].first = first;
            holds[n_holds].last = last;
            holds[n_holds].player = player - 1;
            input_name(name, &holds[n_holds].device, &holds[n_holds].id);
            n_holds++;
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
        if (!strcmp(variable->key, "genesis_plus_gx_gun_input")) {
            variable->value = "lightgun"; /* the default without a value is touchscreen */
            return true;
        }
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

static size_t audio_batch(const int16_t *data, size_t count)
{
    if (audio_file && fwrite(data, 2 * sizeof *data, count, audio_file) != count)
        die("cannot write the audio");
    audio_samples += count;
    return count;
}
static void audio(int16_t left, int16_t right) { (void)left; (void)right; }
static void input_poll(void) {}

static int16_t input_state(unsigned port, unsigned device, unsigned index, unsigned id)
{
    (void)index;
    for (unsigned i = 0; i < n_holds; i++)
        if (holds[i].player == port && holds[i].device == device && holds[i].id == id
            && frame >= holds[i].first && frame <= holds[i].last)
            return device == RETRO_DEVICE_MOUSE && id == RETRO_DEVICE_ID_MOUSE_X ? 8 : 1;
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
    for (unsigned i = 0; i < n_devices; i++)
        CORE(void, retro_set_controller_port_device, unsigned, unsigned)(devices[i].port,
                                                                         devices[i].id);

    void (*run_frame)(void) = CORE(void, retro_run, void);
    void *(*memory_data)(unsigned) = CORE(void *, retro_get_memory_data, unsigned);
    size_t (*memory_size)(unsigned) = CORE(size_t, retro_get_memory_size, unsigned);

    FILE *audio_frames = NULL;
    if (want_audio) {
        struct retro_system_av_info av;
        CORE(void, retro_get_system_av_info, struct retro_system_av_info *)(&av);
        char path[1024];
        snprintf(path, sizeof path, "%s/audio.rate", out_dir);
        FILE *rate = fopen(path, "w");
        if (!rate || fprintf(rate, "%f\n", av.timing.sample_rate) < 0 || fclose(rate))
            die("cannot write %s", path);
        snprintf(path, sizeof path, "%s/audio.raw", out_dir);
        audio_file = fopen(path, "wb");
        snprintf(path, sizeof path, "%s/audio.frames", out_dir);
        audio_frames = fopen(path, "w");
        if (!audio_file || !audio_frames)
            die("cannot create the audio files");
    }

    for (frame = 1; frame <= total; frame++) {
        run_frame();
        if (audio_frames)
            fprintf(audio_frames, "%zu\n", audio_samples);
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
    if (audio_frames && (fclose(audio_frames) || fclose(audio_file)))
        die("cannot write the audio");
    free(rom);
    free(script);
    return 0;
}
