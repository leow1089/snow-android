/* Stands in for libexynosgscaler, which needs Samsung's kernel. libcsc names
 * these, but only reaches them with the hardware conversion that the codecs are
 * not built to ask for, so every one of them just fails. */
#include <stddef.h>

void *exynos_gsc_create(void) { return NULL; }
void *exynos_gsc_create_exclusive(void) { return NULL; }
void exynos_gsc_destroy(void) { }
int exynos_gsc_convert(void) { return -1; }
int exynos_gsc_set_src_format(void) { return -1; }
int exynos_gsc_set_dst_format(void) { return -1; }
int exynos_gsc_set_rotation(void) { return -1; }
int exynos_gsc_set_src_addr(void) { return -1; }
int exynos_gsc_set_dst_addr(void) { return -1; }
