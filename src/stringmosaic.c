/* stringmosaic.c - the module of string sets: sets file, function language, composites, picks, memory plan.
 * It is built on its own (Makefile, CMakeLists.txt) or together with the program that uses it. A single C file that includes every part, in the order in which they depend on one another: no part includes another one. */
#define _GNU_SOURCE
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <errno.h>
#include <ctype.h>
#include <math.h>
#include <time.h>
#include <limits.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif
#include "mosaic_sys.h"
#include "mosaic_unicode.h"
#include "mosaic_util.h"
#include "stringmosaic_hash.h"
#include "stringmosaic.h"
#include "stringmosaic_device.h"
#include "stringmosaic_testing.h"
#include "mosaic_types.h"
#include "mosaic_picktypes.h"
#include "mosaic_ctx.h"
#include "mosaic_state.h"
#include "mosaic_internal.h"
#include "mosaic_lex.h"
#include "mosaic_ast.h"
#include "mosaic_regex.h"
#include "mosaic_pickcond.h"
#include "mosaic_pieceexpr.h"
#include "mosaic_onefn.h"
#include "mosaic_steps.h"
#include "mosaic_sets.h"
#include "mosaic_text.h"
#include "mosaic_plan.h"
#include "mosaic_expand.h"
#include "mosaic_pushdown.h"
#include "mosaic_functions.h"
#include "mosaic_pipeline.h"
#include "mosaic_pickpool.h"
#include "mosaic_header.h"
#include "mosaic_bind.h"
#include "mosaic_render.h"
#include "mosaic_pickset.h"
#include "mosaic_combread.h"
#include "mosaic_reader.h"
#include "mosaic_build.h"
#include "mosaic_pickplan.h"
#include "mosaic_composite.h"
#include "mosaic_pickengine.h"
#include "mosaic_sig.h"
#include "mosaic_stream.h"
#include "mosaic_count.h"
#include "mosaic_compose.h"
#include "mosaic_countf.h"
#include "mosaic_device_cl.h"
#include "mosaic_device.h"
#include "mosaic_free.h"
#include "mosaic_api.h"
#ifdef MOSAIC_TESTING
#include "mosaic_pdump.h"                     /* the tools of the tests: only in the tool stringmosaic */
#endif
