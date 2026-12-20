"""Test generator for baffling-birthdays.

The statistical tests are Pearson chi-squared tests, computed in floating
point. Every expected count below is derived from the calendar, and every
critical value is quoted from R so that it can be checked independently.
"""

from decimal import Decimal

# Birthdates are requested in groups, with seeds 1, 2, 3, ...
GROUP_SIZE = 25
GROUP_COUNT = 4380
SAMPLE_SIZE = GROUP_SIZE * GROUP_COUNT

FIRST_YEAR = 1901
LAST_YEAR = 2099
MONTH_LENGTHS = [31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31]


def is_leap(year):
    return year % 4 == 0 and (year % 100 != 0 or year % 400 == 0)


YEARS = [y for y in range(FIRST_YEAR, LAST_YEAR + 1) if not is_leap(y)]
BIRTHDAYS = [
    (m + 1, d + 1) for m, length in enumerate(MONTH_LENGTHS) for d in range(length)
]

assert len(YEARS) == 150 and len(BIRTHDAYS) == 365
# Each of the 150 * 365 equally likely birthdates is expected exactly twice.
PER_DATE = SAMPLE_SIZE // (len(YEARS) * len(BIRTHDAYS))
assert PER_DATE * len(YEARS) * len(BIRTHDAYS) == SAMPLE_SIZE

# Each of the ten statistical tests rejects a correct solution with probability
# below 1/10000, so that all ten together do so with probability below 1/1000.
ALPHA = "1/10000"

# R: qchisq(1 - 1/10000, df)
CRITICAL_VALUES = {
    11: "37.3669864379973",
    24: "58.612969748302",
    30: "67.6326302574144",
    47: "91.8411828889075",
    149: "221.897439244289",
    364: "472.994710952556",
}

# The probability that 25 people share a birthday is
# R: p <- 1 - prod((365 - 0:24) / 365)            # 0.568699703969464
# and the number of groups with a shared birthday, among 4380, is binomial.
# R: qbinom(1/20000, 4380, p)                     # 2363
# R: qbinom(1 - 1/20000, 4380, p)                 # 2618
SHARED_MIN = 2363
SHARED_MAX = 2618
assert (GROUP_SIZE, GROUP_COUNT) == (25, 4380)

# Tolerances for the estimated probabilities, in percentage points, when a
# solution generates at least 10000 groups. For a group of n people:
# R: p <- 1 - prod((365 - 0:(n - 1)) / 365)
# R: 100 * max(p - qbinom(1/20000, 10000, p) / 10000, qbinom(1 - 1/20000, 10000, p) / 10000 - p)
# This gives 1.265182229 for n = 10, 1.949723432 for n = 23, and 0.135957597 for n = 70,
# which are rounded up. More groups give a more precise estimate.
TOLERANCES = {1: "0", 10: "1.3", 23: "2.0", 70: "0.15"}


def expected_counts(cell, cells):
    """Expected number of sampled birthdates in each cell."""
    counts = [0] * cells
    for index, year in enumerate(YEARS):
        for day_of_year, (month, day) in enumerate(BIRTHDAYS):
            counts[cell(year, index, month, day, day_of_year)] += PER_DATE
    assert sum(counts) == SAMPLE_SIZE
    return counts


# name: (cells, cell function, description of the cell, what a failure means)
TESTS = {
    "days": (
        31,
        lambda year, index, month, day, day_of_year: day - 1,
        "day of the month, 1..31",
        "Days of the month do not have the expected distribution",
    ),
    "months": (
        12,
        lambda year, index, month, day, day_of_year: month - 1,
        "month, 1..12",
        "Months do not have the expected distribution; "
        "note that longer months are more likely",
    ),
    "birthdays": (
        365,
        lambda year, index, month, day, day_of_year: day_of_year,
        "day of the year, January 1 to December 31",
        "Days of the year are not uniformly distributed",
    ),
    "years": (
        150,
        lambda year, index, month, day, day_of_year: index,
        "valid year, 1901..2099 without leap years",
        "Years are not uniformly distributed",
    ),
    "remainders": (
        48,
        lambda year, index, month, day, day_of_year: (year % 4 - 1) * 16
        + (month % 4) * 4
        + day % 4,
        "combination (year % 4, month % 4, day % 4)",
        "Year, month and day are not independent",
    ),
    "years_and_birthdays": (
        25,
        lambda year, index, month, day, day_of_year: (index % 5) * 5 + day_of_year % 5,
        "combination (year index % 5, day of year % 5)",
        "The year and the birthday are not independent",
    ),
}


def table(name):
    cells, cell, what, _ = TESTS[name]
    expected = expected_counts(cell, cells)
    df = len(expected) - 1
    if len(set(expected)) == 1:
        expected = expected[:1]
    numbers = ", ".join(str(e) for e in expected)
    return f"""
/*
 * Expected count of each {what},
 * among {SAMPLE_SIZE} birthdates.
 *
 * qchisq(1 - {ALPHA}, df = {df}) = {CRITICAL_VALUES[df]}
 */
static const uint16_t {name}_expected[{len(expected)}] = {{ {numbers} }};
#define {name.upper()}_CRITICAL_VALUE {CRITICAL_VALUES[df]}
"""


INTRODUCTION = f"""
/*
 * The statistical tests request GROUP_COUNT groups of GROUP_SIZE birthdates,
 * with seeds 1, 2, 3, ..., GROUP_COUNT.
 *
 * Each test is a chi-squared test at p < {ALPHA}. Together with the three
 * estimated probabilities, which have tolerances at the same level, that makes
 * ten tests, so a correct solution has less than one chance in a thousand of
 * failing any.
 * The critical values are quoted from R.
 */"""
CHI_SQUARED = """
/*
 * Returns chi-squared = sum((observed - expected)^2 / expected) for the sample,
 * where cell() assigns each birthdate to one of the cells.
 * When there are fewer expected counts than cells, they are repeated.
 */
static double chi_squared(unsigned (*cell)(birthdate_t), size_t cells, const uint16_t *expected,
                          size_t expected_count) {
    uint32_t observed[365] = {0};
    double result = 0.0;

    generate_sample();
    for (size_t group = 0; group < GROUP_COUNT; ++group) {
        for (size_t i = 0; i < GROUP_SIZE; ++i) {
            TEST_ASSERT_TRUE_MESSAGE(is_valid(sample[group][i]), "Invalid birthdate");
            observed[cell(sample[group][i])]++;
        }
    }
    for (size_t i = 0; i < cells; ++i) {
        const double count = expected[i % expected_count];
        const double difference = observed[i] - count;
        result += difference * difference / count;
    }
    return result;
}
"""

FUNC_PROTO = (
    f"""\
#include "vendor/unity.h"

#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define ARRAY_SIZE(x) (sizeof(x) / sizeof(x[0]))

typedef struct {{
    uint8_t day;   // 1..31
    uint8_t month; // 1..12
    uint16_t year; // 1901..2099, leap years excluded
}} birthdate_t;

extern bool shared_birthday(const birthdate_t *birthdates, size_t count);
extern void random_birthdates(birthdate_t *dest, size_t count, uint32_t seed);

// Returns a percentage: 0.0 to 100.0
extern double estimated_probability_of_shared_birthday(size_t group_size, uint32_t seed);
{INTRODUCTION}
#define GROUP_SIZE {GROUP_SIZE}
#define GROUP_COUNT {GROUP_COUNT}

static const uint8_t month_lengths[12] = {{ {", ".join(map(str, MONTH_LENGTHS))} }};
"""
    + "".join(table(name) for name in TESTS)
    + f"""
/*
 * The probability that {GROUP_SIZE} people share a birthday is
 * R: p <- 1 - prod((365 - 0:24) / 365)   # 0.568699703969464
 * The number of groups with a shared birthday is binomial, with bounds
 * R: qbinom(1/20000, {GROUP_COUNT}, p)       # {SHARED_MIN}
 * R: qbinom(1 - 1/20000, {GROUP_COUNT}, p)   # {SHARED_MAX}
 */
#define SHARED_MIN {SHARED_MIN}
#define SHARED_MAX {SHARED_MAX}

/*
 * The estimated probabilities are compared with the exact ones, as percentages.
 * The tolerances allow for an estimate from at least 10000 random groups.
 * For a group of n people:
 * R: p <- 1 - prod((365 - 0:(n - 1)) / 365)
 * R: 100 * max(p - qbinom(1/20000, 10000, p) / 10000, qbinom(1 - 1/20000, 10000, p) / 10000 - p)
 * This gives 1.265182229 for n = 10, 1.949723432 for n = 23, and 0.135957597 for n = 70.
 */

static birthdate_t sample[GROUP_COUNT][GROUP_SIZE];

static void generate_sample(void) {{
    static bool generated = false;
    if (generated) {{
        return;
    }}
    for (uint32_t group = 0; group < GROUP_COUNT; ++group) {{
        random_birthdates(sample[group], GROUP_SIZE, group + 1);
    }}
    generated = true;
}}

static bool is_valid(birthdate_t date) {{
    return date.year >= {FIRST_YEAR} && date.year <= {LAST_YEAR} && date.year % 4 != 0 &&
           date.month >= 1 && date.month <= 12 &&
           date.day >= 1 && date.day <= month_lengths[date.month - 1];
}}

// 0..149, counting the valid years from {FIRST_YEAR}
static unsigned year_index(birthdate_t date) {{
    const unsigned years = date.year - {FIRST_YEAR};
    return years - years / 4;
}}

// 0..364
static unsigned day_of_year(birthdate_t date) {{
    unsigned days = date.day - 1;
    for (unsigned month = 1; month < date.month; ++month) {{
        days += month_lengths[month - 1];
    }}
    return days;
}}

static unsigned days_cell(birthdate_t date) {{
    return date.day - 1;
}}

static unsigned months_cell(birthdate_t date) {{
    return date.month - 1;
}}

static unsigned birthdays_cell(birthdate_t date) {{
    return day_of_year(date);
}}

static unsigned years_cell(birthdate_t date) {{
    return year_index(date);
}}

static unsigned remainders_cell(birthdate_t date) {{
    return (date.year % 4 - 1) * 16 + (date.month % 4) * 4 + date.day % 4;
}}

static unsigned years_and_birthdays_cell(birthdate_t date) {{
    return (year_index(date) % 5) * 5 + day_of_year(date) % 5;
}}
{CHI_SQUARED}
// Reference implementation, for comparison on random groups
static bool has_shared_birthday(const birthdate_t *birthdates, size_t count) {{
    bool seen[365] = {{false}};
    for (size_t i = 0; i < count; ++i) {{
        const unsigned birthday = day_of_year(birthdates[i]);
        if (seen[birthday]) {{
            return true;
        }}
        seen[birthday] = true;
    }}
    return false;
}}
"""
)


def extra_cases():
    names = {
        "same seed gives the same birthdates": "same_seed",
        "different seeds give different birthdates": "different_seeds",
        "birthdays are random": "birthdays",
        "years are random": "years",
        "years months and days are independent": "remainders",
        "years and birthdays are independent": "years_and_birthdays",
        "random groups share a birthday as often as expected": "shared",
    }
    return [
        {
            "description": description,
            "property": "randomBirthdates",
            "input": {},
            "expected": {name: {"random": True}},
        }
        for description, name in names.items()
    ]


def array_literal(numbers):
    return str(numbers).replace("[", "{").replace("]", "}")


def gen_shared_birthday(prop, inp, expected):
    birthdates = [
        [int(part) for part in reversed(date.split("-"))] for date in inp["birthdates"]
    ]
    return f"""\
const birthdate_t birthdates[] = {array_literal(birthdates)};
TEST_ASSERT_{str(expected).upper()}({prop}(birthdates, ARRAY_SIZE(birthdates)));
"""


def gen_length(prop):
    return f"""\
birthdate_t buffer[GROUP_SIZE + 3];

memset(buffer, 0xff, sizeof(buffer));
{prop}(buffer, 0, 7);
for (size_t i = 0; i < ARRAY_SIZE(buffer); ++i) {{
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(0xffff, buffer[i].year, "No birthdates were requested");
}}
{prop}(buffer, GROUP_SIZE, 7);
for (size_t i = 0; i < GROUP_SIZE; ++i) {{
    TEST_ASSERT_TRUE_MESSAGE(is_valid(buffer[i]), "Invalid birthdate");
}}
for (size_t i = GROUP_SIZE; i < ARRAY_SIZE(buffer); ++i) {{
    TEST_ASSERT_EQUAL_HEX16_MESSAGE(0xffff, buffer[i].year, "Too many birthdates were written");
}}
"""


def gen_valid():
    return """\
generate_sample();
for (size_t group = 0; group < GROUP_COUNT; ++group) {
    for (size_t i = 0; i < GROUP_SIZE; ++i) {
        const birthdate_t date = sample[group][i];
        TEST_ASSERT_MESSAGE(date.year >= 1901 && date.year <= 2099, "A year must be in the range 1901..2099");
        TEST_ASSERT_MESSAGE(date.year % 4 != 0, "A year must not be a leap year");
        TEST_ASSERT_MESSAGE(date.month >= 1 && date.month <= 12, "A month must be in the range 1..12");
        TEST_ASSERT_MESSAGE(date.day >= 1 && date.day <= month_lengths[date.month - 1],
                            "A day must be valid for its month");
    }
}
"""


def gen_seeds(prop, same):
    if same:
        check = 'TEST_ASSERT_EQUAL_MEMORY_MESSAGE(first, second, sizeof(first), "The same seed must give the same birthdates");'
    else:
        check = 'TEST_ASSERT_MESSAGE(memcmp(first, second, sizeof(first)) != 0, "Different seeds must give different birthdates");'
    return f"""\
birthdate_t first[GROUP_SIZE];
birthdate_t second[GROUP_SIZE];

{prop}(first, GROUP_SIZE, 1);
{prop}(second, GROUP_SIZE, {1 if same else 2});
{check}
"""


def gen_chi_squared(name):
    upper = name.upper()
    cells, _, _, message = TESTS[name]
    return f"""\
const double statistic = chi_squared({name}_cell, {cells}, {name}_expected, ARRAY_SIZE({name}_expected));
TEST_ASSERT_MESSAGE(statistic <= {upper}_CRITICAL_VALUE, "{message}");
"""


def gen_shared():
    return """\
unsigned shared = 0;

generate_sample();
for (size_t group = 0; group < GROUP_COUNT; ++group) {
    for (size_t i = 0; i < GROUP_SIZE; ++i) {
        TEST_ASSERT_TRUE_MESSAGE(is_valid(sample[group][i]), "Invalid birthdate");
    }
    const bool expected = has_shared_birthday(sample[group], GROUP_SIZE);
    TEST_ASSERT_EQUAL_MESSAGE(expected, shared_birthday(sample[group], GROUP_SIZE),
                              "Wrong result for a group of random birthdates");
    shared += expected;
}
TEST_ASSERT_MESSAGE(shared >= SHARED_MIN, "Too few groups of 25 random birthdates share a birthday");
TEST_ASSERT_MESSAGE(shared <= SHARED_MAX, "Too many groups of 25 random birthdates share a birthday");
"""


def gen_estimate(prop, inp, expected):
    group_size = inp["groupSize"]
    tolerance = Decimal(TOLERANCES[group_size])
    expected = Decimal(str(expected))
    call = f"{prop}({group_size}, 1)"
    if tolerance == 0:
        return f'TEST_ASSERT_MESSAGE({call} == 0.0, "Expected 0 percent");\n'
    return f"""\
const double actual = {call};
TEST_ASSERT_MESSAGE(fabs(actual - {expected}) <= {tolerance}, "Expected {expected} percent");
"""


def gen_func_body(prop, inp, expected):
    if prop == "shared_birthday":
        return gen_shared_birthday(prop, inp, expected)
    if prop == "estimated_probability_of_shared_birthday":
        return gen_estimate(prop, inp, expected)
    if expected == "length == groupsize":
        return gen_length(prop)
    (name,) = expected
    if name == "same_seed":
        return gen_seeds(prop, True)
    if name == "different_seeds":
        return gen_seeds(prop, False)
    if name == "shared":
        return gen_shared()
    if expected[name] == {"leapYear": False}:
        return gen_valid()
    return gen_chi_squared(name)
