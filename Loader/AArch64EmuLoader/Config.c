#include "Aarch64Emu/Protocol/AArch64EmuLoader.h"
#include "Aarch64Emu/Log.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <getopt.h>

#define DEFAULT_RAM_SIZE    (256ULL * 1024 * 1024)
#define DEFAULT_RAM_BASE    0x800000000ULL

static void print_usage(const char *prog)
{
    printf("RosettaNext - AArch64 (Apple Silicon) System Emulator\n");
    printf("  Three-module architecture: Loader + CpuEmu + DevEmu\n\n");
    printf("Usage: %s [options] [image]\n\n", prog);
    printf("Options:\n");
    printf("  -m, --memory <size>   RAM size in MB (default: 256)\n");
    printf("  -e, --entry <addr>    Entry point address (hex)\n");
    printf("  -s, --step            Single-step mode\n");
    printf("  -n, --max-insns <n>   Max instructions to execute\n");
    printf("  -i, --dump-ir         Dump IR for each translated block\n");
    printf("  -v, --verbose         Verbose output (debug level)\n");
    printf("  -q, --quiet           Quiet mode (errors only)\n");
    printf("  -t, --test            Run built-in self-test\n");
    printf("  -h, --help            Show this help\n");
}

rosetta_status_t emu_loader_parse_config(emu_loader_context_t *ctx,
                                         int argc, char *argv[])
{
    ctx->config.ram_size    = DEFAULT_RAM_SIZE;
    ctx->config.ram_base    = DEFAULT_RAM_BASE;
    ctx->config.entry_point = DEFAULT_RAM_BASE;
    ctx->config.image_file  = NULL;
    ctx->config.dump_ir     = false;
    ctx->config.single_step = false;
    ctx->config.max_insns   = 0;
    ctx->config.log_level   = LOG_INFO;

    static struct option long_options[] = {
        {"memory",    required_argument, 0, 'm'},
        {"entry",     required_argument, 0, 'e'},
        {"step",      no_argument,       0, 's'},
        {"max-insns", required_argument, 0, 'n'},
        {"dump-ir",   no_argument,       0, 'i'},
        {"verbose",   no_argument,       0, 'v'},
        {"quiet",     no_argument,       0, 'q'},
        {"test",      no_argument,       0, 't'},
        {"help",      no_argument,       0, 'h'},
        {0, 0, 0, 0}
    };

    optind = 1;
    int opt;
    while ((opt = getopt_long(argc, argv, "m:e:sn:ivqth", long_options, NULL)) != -1) {
        switch (opt) {
        case 'm': ctx->config.ram_size = (uint64_t)atol(optarg) * 1024 * 1024; break;
        case 'e': ctx->config.entry_point = strtoull(optarg, NULL, 16); break;
        case 's': ctx->config.single_step = true; break;
        case 'n': ctx->config.max_insns = (uint64_t)atoll(optarg); break;
        case 'i': ctx->config.dump_ir = true; break;
        case 'v': ctx->config.log_level = LOG_DEBUG; break;
        case 'q': ctx->config.log_level = LOG_ERROR; break;
        case 't': return (rosetta_status_t)-1;
        case 'h': print_usage(argv[0]); return (rosetta_status_t)-2;
        default:  print_usage(argv[0]); return ROSETTA_ERR_INVALID;
        }
    }

    if (optind < argc)
        ctx->config.image_file = argv[optind];

    return ROSETTA_OK;
}
