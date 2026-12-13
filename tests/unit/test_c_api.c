#include <ito/ito.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void check(int cond, const char* expr)
{
    if (!cond) {
        fprintf(stderr, "c_api test failed: %s\n", expr);
        exit(1);
    }
}

int main(void)
{
    const char* ver = ito_version();
    check(ver != NULL, "ver != NULL");
    check(strcmp(ver, ITO_EXPECTED_VERSION) == 0, "version matches");

    ItoConfig cfg = ito_config_default();
    check(cfg.max_errors == 100, "default error limit");
    check(cfg.max_warnings == 100, "default warning limit");
    check(cfg.allocator.realloc_pfn != NULL, "default allocator realloc_pfn != NULL");

    check(cfg.io.open_read_pfn != NULL, "default io opens files");
    check(cfg.io.read_pfn != NULL, "default io reads files");
    check(cfg.io.close_pfn != NULL, "default io closes files");

    void* ptr = cfg.allocator.realloc_pfn(cfg.allocator.userdata, NULL, 0, 64);
    check(ptr != NULL, "default allocator allocates");
    void* freed = cfg.allocator.realloc_pfn(cfg.allocator.userdata, ptr, 64, 0);
    check(freed == NULL, "default allocator frees");

    return 0;
}
