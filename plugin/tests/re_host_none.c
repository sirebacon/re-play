/* the session runtime asks for a host; these tests run with none */
#include "re_host.h"
const ReHost *re_host(void) { return NULL; }
