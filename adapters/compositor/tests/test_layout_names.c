#include <string.h>

#include "check.h"
#include "input/layout_names.h"

static keyboard_layout build(const char *layouts, const char *variants, uint32_t count)
{
    layout_names_rules rules = { layouts, variants, NULL, NULL };
    keyboard_layout out;
    layout_names_build(&rules, count, &out);
    return out;
}

static void test_variants_padded_to_layout_count(void)
{
    keyboard_layout out = build("us,ru", "", 2);
    CHECK(strcmp(out.layouts, "us,ru") == 0);
    CHECK(strcmp(out.variants, ",") == 0);
    CHECK_INT_EQ(2, out.count);
    CHECK_INT_EQ(0, out.group);
}

static void test_empty_variant_entries_kept(void)
{
    keyboard_layout out = build("us,ru", ",phonetic", 2);
    CHECK(strcmp(out.variants, ",phonetic") == 0);
    out = build("us,ru", "intl", 2);
    CHECK(strcmp(out.variants, "intl,") == 0);
}

static void test_lists_cut_to_compiled_count(void)
{
    keyboard_layout out = build("us,ru,de,fr,es", "a,b,c,d,e", 4);
    CHECK(strcmp(out.layouts, "us,ru,de,fr") == 0);
    CHECK(strcmp(out.variants, "a,b,c,d") == 0);
}

static void test_empty_layout_uses_defaults(void)
{
    layout_names_rules rules = { "", "phonetic", "de,fr", "nodeadkeys" };
    keyboard_layout out;
    layout_names_build(&rules, 2, &out);
    CHECK(strcmp(out.layouts, "de,fr") == 0);
    CHECK(strcmp(out.variants, "nodeadkeys,") == 0);
}

static void test_no_defaults_falls_back_to_us(void)
{
    keyboard_layout out = build(NULL, NULL, 1);
    CHECK(strcmp(out.layouts, "us") == 0);
    CHECK(strcmp(out.variants, "") == 0);
}

int main(void)
{
    static const check_case cases[] = {
        {"variants_padded_to_layout_count", test_variants_padded_to_layout_count},
        {"empty_variant_entries_kept", test_empty_variant_entries_kept},
        {"lists_cut_to_compiled_count", test_lists_cut_to_compiled_count},
        {"empty_layout_uses_defaults", test_empty_layout_uses_defaults},
        {"no_defaults_falls_back_to_us", test_no_defaults_falls_back_to_us},
    };
    return check_run(cases, sizeof(cases) / sizeof(cases[0]));
}
