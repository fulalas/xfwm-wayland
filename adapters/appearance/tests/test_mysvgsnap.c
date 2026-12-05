#include <string.h>

#include <glib.h>

#include "check.h"
#include "mysvgsnap.h"

static const SvgCanvas canvas = { { 10, 20, 2.0 }, { 10, 20, 2.0 } };

static void check_snap(const char *svg, const char *expected)
{
    char *snapped = svgSnap(svg, &canvas);

    CHECK(strcmp(snapped, expected) == 0);
    g_free(snapped);
}

static void test_arc_compact_flags(void)
{
    check_snap("<path d=\"M0 0A5 5 0 0110 10\"/>", "<path d=\"M0 0A5 5 0 0 1 10 10\"/>");
}

static void test_arc_bad_flag_keeps_path(void)
{
    check_snap("<path d=\"M0 0A5 5 0 2 1 10 10\"/>", "<path d=\"M0 0A5 5 0 2 1 10 10\"/>");
}

static void test_group_transform_keeps_document(void)
{
    static const char svg[] = "<g transform=\"scale(2)\"><path d=\"M0,0L5,5\"/></g>";

    check_snap(svg, svg);
}

static void test_path_without_transform_is_rewritten(void)
{
    check_snap("<g><path d=\"M0,0L5,5\"/></g>", "<g><path d=\"M0 0L5 5\"/></g>");
}

static void test_relative_commands(void)
{
    check_snap("<path d=\"M0 0l5 5\"/>", "<path d=\"M0 0L5 5\"/>");
    check_snap("<path d=\"M1 2h3v4\"/>", "<path d=\"M1 2H4V6\"/>");
    check_snap("<path d=\"M1 1c1 1 2 2 3 3\"/>", "<path d=\"M1 1C2 2 3 3 4 4\"/>");
    check_snap("<path d=\"M1 1a5 5 0 0110 10\"/>", "<path d=\"M1 1A5 5 0 0 1 11 11\"/>");
}

static void test_relative_implicit_repeat(void)
{
    check_snap("<path d=\"m1 1 2 2\"/>", "<path d=\"M1 1 3 3\"/>");
    check_snap("<path d=\"M1 1c1 0 1 0 1 0 1 0 1 0 1 0\"/>", "<path d=\"M1 1C2 1 2 1 2 1 3 1 3 1 3 1\"/>");
}

static void test_relative_after_close(void)
{
    check_snap("<path d=\"M2 2l1 0z l1 1\"/>", "<path d=\"M2 2L3 2ZL3 3\"/>");
    check_snap("<path d=\"m1 1l1 0zm2 2l1 1\"/>", "<path d=\"M1 1L2 1ZM3 3L4 4\"/>");
}

int main(void)
{
    static const check_case cases[] = {
        { "arc_compact_flags", test_arc_compact_flags },
        { "arc_bad_flag_keeps_path", test_arc_bad_flag_keeps_path },
        { "group_transform_keeps_document", test_group_transform_keeps_document },
        { "path_without_transform_is_rewritten", test_path_without_transform_is_rewritten },
        { "relative_commands", test_relative_commands },
        { "relative_implicit_repeat", test_relative_implicit_repeat },
        { "relative_after_close", test_relative_after_close },
    };

    return check_run(cases, sizeof cases / sizeof cases[0]);
}
