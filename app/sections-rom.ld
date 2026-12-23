/* SPDX-License-Identifier: Apache-2.0 */
/* The REST API's static HTTP resources (rest.c). */
#include <zephyr/linker/iterable_sections.h>

ITERABLE_SECTION_ROM(http_resource_desc_dummy_http, Z_LINK_ITERABLE_SUBALIGN)
