#include "vendor/unity.h"

#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define ARRAY_SIZE(x) (sizeof(x) / sizeof(x[0]))

typedef struct {
    uint8_t day;    // 1..31
    uint8_t month;  // 1..12
    uint16_t year;  // 1901..2099, leap years excluded
} birthdate_t;

extern bool shared_birthday(const birthdate_t *birthdates, size_t count);
extern void random_birthdates(birthdate_t *dest, size_t count, uint32_t seed);

// Returns a percentage: 0.0 to 100.0
extern double estimated_probability_of_shared_birthday(size_t group_size, uint32_t seed);

/*
 * The statistical tests request GROUP_COUNT groups of GROUP_SIZE birthdates,
 * with seeds 1, 2, 3, ..., GROUP_COUNT.
 *
 * Each test is a chi-squared test at p < 1/10000. Together with the three
 * estimated probabilities, which have tolerances at the same level, that makes
 * ten tests, so a correct solution has less than one chance in a thousand of
 * failing any.
 * The critical values are quoted from R.
 */
#define GROUP_SIZE 25
#define GROUP_COUNT 4380

static const uint8_t month_lengths[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

/*
 * Expected count of each day of the month, 1..31,
 * among 109500 birthdates.
 *
 * qchisq(1 - 1/10000, df = 30) = 67.6326302574144
 */
static const uint16_t days_expected[31] = {3600, 3600, 3600, 3600, 3600, 3600, 3600, 3600, 3600, 3600, 3600, 3600, 3600, 3600, 3600, 3600,
                                           3600, 3600, 3600, 3600, 3600, 3600, 3600, 3600, 3600, 3600, 3600, 3600, 3300, 3300, 2100};
#define DAYS_CRITICAL_VALUE 67.6326302574144

/*
 * Expected count of each month, 1..12,
 * among 109500 birthdates.
 *
 * qchisq(1 - 1/10000, df = 11) = 37.3669864379973
 */
static const uint16_t months_expected[12] = {9300, 8400, 9300, 9000, 9300, 9000, 9300, 9300, 9000, 9300, 9000, 9300};
#define MONTHS_CRITICAL_VALUE 37.3669864379973

/*
 * Expected count of each day of the year, January 1 to December 31,
 * among 109500 birthdates.
 *
 * qchisq(1 - 1/10000, df = 364) = 472.994710952556
 */
static const uint16_t birthdays_expected[1] = {300};
#define BIRTHDAYS_CRITICAL_VALUE 472.994710952556

/*
 * Expected count of each valid year, 1901..2099 without leap years,
 * among 109500 birthdates.
 *
 * qchisq(1 - 1/10000, df = 149) = 221.897439244289
 */
static const uint16_t years_expected[1] = {730};
#define YEARS_CRITICAL_VALUE 221.897439244289

/*
 * Expected count of each combination (year % 4, month % 4, day % 4),
 * among 109500 birthdates.
 *
 * qchisq(1 - 1/10000, df = 47) = 91.8411828889075
 */
static const uint16_t remainders_expected[48] = {2100, 2400, 2400, 2300, 2100, 2400, 2400, 2300, 2100, 2300, 2300, 2200,
                                                 2100, 2400, 2400, 2300, 2100, 2400, 2400, 2300, 2100, 2400, 2400, 2300,
                                                 2100, 2300, 2300, 2200, 2100, 2400, 2400, 2300, 2100, 2400, 2400, 2300,
                                                 2100, 2400, 2400, 2300, 2100, 2300, 2300, 2200, 2100, 2400, 2400, 2300};
#define REMAINDERS_CRITICAL_VALUE 91.8411828889075

/*
 * Expected count of each combination (year index % 5, day of year % 5),
 * among 109500 birthdates.
 *
 * qchisq(1 - 1/10000, df = 24) = 58.612969748302
 */
static const uint16_t years_and_birthdays_expected[1] = {4380};
#define YEARS_AND_BIRTHDAYS_CRITICAL_VALUE 58.612969748302

/*
 * The probability that 25 people share a birthday is
 * R: p <- 1 - prod((365 - 0:24) / 365)   # 0.568699703969464
 * The number of groups with a shared birthday is binomial, with bounds
 * R: qbinom(1/20000, 4380, p)       # 2363
 * R: qbinom(1 - 1/20000, 4380, p)   # 2618
 */
#define SHARED_MIN 2363
#define SHARED_MAX 2618

/*
 * The estimated probabilities are compared with the exact ones, as percentages.
 * The tolerances allow for an estimate from at least 10000 random groups.
 * For a group of n people:
 * R: p <- 1 - prod((365 - 0:(n - 1)) / 365)
 * R: 100 * max(p - qbinom(1/20000, 10000, p) / 10000, qbinom(1 - 1/20000, 10000, p) / 10000 - p)
 * This gives 1.265182229 for n = 10, 1.949723432 for n = 23, and 0.135957597 for n = 70.
 */

static birthdate_t sample[GROUP_COUNT][GROUP_SIZE];

static void generate_sample(void) {
    static bool generated = false;
    if (generated) {
        return;
    }
    for (uint32_t group = 0; group < GROUP_COUNT; ++group) {
        random_birthdates(sample[group], GROUP_SIZE, group + 1);
    }
    generated = true;
}

static bool is_valid(birthdate_t date) {
    return date.year >= 1901 && date.year <= 2099 && date.year % 4 != 0 && date.month >= 1 && date.month <= 12 && date.day >= 1 &&
           date.day <= month_lengths[date.month - 1];
}

// 0..149, counting the valid years from 1901
static unsigned year_index(birthdate_t date) {
    const unsigned years = date.year - 1901;
    return years - years / 4;
}

// 0..364
static unsigned day_of_year(birthdate_t date) {
    unsigned days = date.day - 1;
    for (unsigned month = 1; month < date.month; ++month) {
        days += month_lengths[month - 1];
    }
    return days;
}

static unsigned days_cell(birthdate_t date) {
    return date.day - 1;
}

static unsigned months_cell(birthdate_t date) {
    return date.month - 1;
}

static unsigned birthdays_cell(birthdate_t date) {
    return day_of_year(date);
}

static unsigned years_cell(birthdate_t date) {
    return year_index(date);
}

static unsigned remainders_cell(birthdate_t date) {
    return (date.year % 4 - 1) * 16 + (date.month % 4) * 4 + date.day % 4;
}

static unsigned years_and_birthdays_cell(birthdate_t date) {
    return (year_index(date) % 5) * 5 + day_of_year(date) % 5;
}

/*
 * Returns chi-squared = sum((observed - expected)^2 / expected) for the sample,
 * where cell() assigns each birthdate to one of the cells.
 * When there are fewer expected counts than cells, they are repeated.
 */
static double chi_squared(unsigned (*cell)(birthdate_t), size_t cells, const uint16_t *expected, size_t expected_count) {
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

// Reference implementation, for comparison on random groups
static bool has_shared_birthday(const birthdate_t *birthdates, size_t count) {
    bool seen[365] = {false};
    for (size_t i = 0; i < count; ++i) {
        const unsigned birthday = day_of_year(birthdates[i]);
        if (seen[birthday]) {
            return true;
        }
        seen[birthday] = true;
    }
    return false;
}

void setUp(void) {
}

void tearDown(void) {
}

void test_one_birthdate(void) {
    const birthdate_t birthdates[] = {{1, 1, 2000}};
    TEST_ASSERT_FALSE(shared_birthday(birthdates, ARRAY_SIZE(birthdates)));
}

void test_two_birthdates_with_same_year_month_and_day(void) {
    TEST_IGNORE();
    const birthdate_t birthdates[] = {{1, 1, 2000}, {1, 1, 2000}};
    TEST_ASSERT_TRUE(shared_birthday(birthdates, ARRAY_SIZE(birthdates)));
}

void test_two_birthdates_with_same_year_and_month_but_different_day(void) {
    TEST_IGNORE();
    const birthdate_t birthdates[] = {{9, 5, 2012}, {17, 5, 2012}};
    TEST_ASSERT_FALSE(shared_birthday(birthdates, ARRAY_SIZE(birthdates)));
}

void test_two_birthdates_with_same_month_and_day_but_different_year(void) {
    TEST_IGNORE();
    const birthdate_t birthdates[] = {{23, 10, 1999}, {23, 10, 1988}};
    TEST_ASSERT_TRUE(shared_birthday(birthdates, ARRAY_SIZE(birthdates)));
}

void test_two_birthdates_with_same_year_but_different_month_and_day(void) {
    TEST_IGNORE();
    const birthdate_t birthdates[] = {{19, 12, 2007}, {27, 4, 2007}};
    TEST_ASSERT_FALSE(shared_birthday(birthdates, ARRAY_SIZE(birthdates)));
}

void test_two_birthdates_with_different_year_month_and_day(void) {
    TEST_IGNORE();
    const birthdate_t birthdates[] = {{4, 8, 1997}, {23, 11, 1963}};
    TEST_ASSERT_FALSE(shared_birthday(birthdates, ARRAY_SIZE(birthdates)));
}

void test_multiple_birthdates_without_shared_birthday(void) {
    TEST_IGNORE();
    const birthdate_t birthdates[] = {{29, 7, 1966}, {12, 2, 1977}, {25, 12, 2001}, {10, 11, 1980}};
    TEST_ASSERT_FALSE(shared_birthday(birthdates, ARRAY_SIZE(birthdates)));
}

void test_multiple_birthdates_with_one_shared_birthday(void) {
    TEST_IGNORE();
    const birthdate_t birthdates[] = {{29, 7, 1966}, {12, 2, 1977}, {29, 7, 2001}, {10, 11, 1980}};
    TEST_ASSERT_TRUE(shared_birthday(birthdates, ARRAY_SIZE(birthdates)));
}

void test_multiple_birthdates_with_more_than_one_shared_birthday(void) {
    TEST_IGNORE();
    const birthdate_t birthdates[] = {{29, 7, 1966}, {12, 2, 1977}, {25, 12, 2001}, {29, 7, 1980}, {12, 2, 2019}};
    TEST_ASSERT_TRUE(shared_birthday(birthdates, ARRAY_SIZE(birthdates)));
}

void test_generate_requested_number_of_birthdates(void) {
    TEST_IGNORE();
    birthdate_t buffer[GROUP_SIZE + 3];

    memset(buffer, 0xff, sizeof(buffer));
    random_birthdates(buffer, 0, 7);
    for (size_t i = 0; i < ARRAY_SIZE(buffer); ++i) {
        TEST_ASSERT_EQUAL_HEX16_MESSAGE(0xffff, buffer[i].year, "No birthdates were requested");
    }
    random_birthdates(buffer, GROUP_SIZE, 7);
    for (size_t i = 0; i < GROUP_SIZE; ++i) {
        TEST_ASSERT_TRUE_MESSAGE(is_valid(buffer[i]), "Invalid birthdate");
    }
    for (size_t i = GROUP_SIZE; i < ARRAY_SIZE(buffer); ++i) {
        TEST_ASSERT_EQUAL_HEX16_MESSAGE(0xffff, buffer[i].year, "Too many birthdates were written");
    }
}

void test_years_are_not_leap_years(void) {
    TEST_IGNORE();
    generate_sample();
    for (size_t group = 0; group < GROUP_COUNT; ++group) {
        for (size_t i = 0; i < GROUP_SIZE; ++i) {
            const birthdate_t date = sample[group][i];
            TEST_ASSERT_MESSAGE(date.year >= 1901 && date.year <= 2099, "A year must be in the range 1901..2099");
            TEST_ASSERT_MESSAGE(date.year % 4 != 0, "A year must not be a leap year");
            TEST_ASSERT_MESSAGE(date.month >= 1 && date.month <= 12, "A month must be in the range 1..12");
            TEST_ASSERT_MESSAGE(date.day >= 1 && date.day <= month_lengths[date.month - 1], "A day must be valid for its month");
        }
    }
}

void test_months_are_random(void) {
    TEST_IGNORE();
    const double statistic = chi_squared(months_cell, 12, months_expected, ARRAY_SIZE(months_expected));
    TEST_ASSERT_MESSAGE(statistic <= MONTHS_CRITICAL_VALUE,
                        "Months do not have the expected distribution; note that longer months are more likely");
}

void test_days_are_random(void) {
    TEST_IGNORE();
    const double statistic = chi_squared(days_cell, 31, days_expected, ARRAY_SIZE(days_expected));
    TEST_ASSERT_MESSAGE(statistic <= DAYS_CRITICAL_VALUE, "Days of the month do not have the expected distribution");
}

void test_for_one_person(void) {
    TEST_IGNORE();
    TEST_ASSERT_MESSAGE(estimated_probability_of_shared_birthday(1, 1) == 0.0, "Expected 0 percent");
}

void test_among_ten_people(void) {
    TEST_IGNORE();
    const double actual = estimated_probability_of_shared_birthday(10, 1);
    TEST_ASSERT_MESSAGE(fabs(actual - 11.694818) <= 1.3, "Expected 11.694818 percent");
}

void test_among_twentythree_people(void) {
    TEST_IGNORE();
    const double actual = estimated_probability_of_shared_birthday(23, 1);
    TEST_ASSERT_MESSAGE(fabs(actual - 50.729723) <= 2.0, "Expected 50.729723 percent");
}

void test_among_seventy_people(void) {
    TEST_IGNORE();
    const double actual = estimated_probability_of_shared_birthday(70, 1);
    TEST_ASSERT_MESSAGE(fabs(actual - 99.915958) <= 0.15, "Expected 99.915958 percent");
}

void test_same_seed_gives_the_same_birthdates(void) {
    TEST_IGNORE();
    birthdate_t first[GROUP_SIZE];
    birthdate_t second[GROUP_SIZE];

    random_birthdates(first, GROUP_SIZE, 1);
    random_birthdates(second, GROUP_SIZE, 1);
    TEST_ASSERT_EQUAL_MEMORY_MESSAGE(first, second, sizeof(first), "The same seed must give the same birthdates");
}

void test_different_seeds_give_different_birthdates(void) {
    TEST_IGNORE();
    birthdate_t first[GROUP_SIZE];
    birthdate_t second[GROUP_SIZE];

    random_birthdates(first, GROUP_SIZE, 1);
    random_birthdates(second, GROUP_SIZE, 2);
    TEST_ASSERT_MESSAGE(memcmp(first, second, sizeof(first)) != 0, "Different seeds must give different birthdates");
}

void test_birthdays_are_random(void) {
    TEST_IGNORE();
    const double statistic = chi_squared(birthdays_cell, 365, birthdays_expected, ARRAY_SIZE(birthdays_expected));
    TEST_ASSERT_MESSAGE(statistic <= BIRTHDAYS_CRITICAL_VALUE, "Days of the year are not uniformly distributed");
}

void test_years_are_random(void) {
    TEST_IGNORE();
    const double statistic = chi_squared(years_cell, 150, years_expected, ARRAY_SIZE(years_expected));
    TEST_ASSERT_MESSAGE(statistic <= YEARS_CRITICAL_VALUE, "Years are not uniformly distributed");
}

void test_years_months_and_days_are_independent(void) {
    TEST_IGNORE();
    const double statistic = chi_squared(remainders_cell, 48, remainders_expected, ARRAY_SIZE(remainders_expected));
    TEST_ASSERT_MESSAGE(statistic <= REMAINDERS_CRITICAL_VALUE, "Year, month and day are not independent");
}

void test_years_and_birthdays_are_independent(void) {
    TEST_IGNORE();
    const double statistic =
        chi_squared(years_and_birthdays_cell, 25, years_and_birthdays_expected, ARRAY_SIZE(years_and_birthdays_expected));
    TEST_ASSERT_MESSAGE(statistic <= YEARS_AND_BIRTHDAYS_CRITICAL_VALUE, "The year and the birthday are not independent");
}

void test_random_groups_share_a_birthday_as_often_as_expected(void) {
    TEST_IGNORE();
    unsigned shared = 0;

    generate_sample();
    for (size_t group = 0; group < GROUP_COUNT; ++group) {
        for (size_t i = 0; i < GROUP_SIZE; ++i) {
            TEST_ASSERT_TRUE_MESSAGE(is_valid(sample[group][i]), "Invalid birthdate");
        }
        const bool expected = has_shared_birthday(sample[group], GROUP_SIZE);
        TEST_ASSERT_EQUAL_MESSAGE(expected, shared_birthday(sample[group], GROUP_SIZE), "Wrong result for a group of random birthdates");
        shared += expected;
    }
    TEST_ASSERT_MESSAGE(shared >= SHARED_MIN, "Too few groups of 25 random birthdates share a birthday");
    TEST_ASSERT_MESSAGE(shared <= SHARED_MAX, "Too many groups of 25 random birthdates share a birthday");
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_one_birthdate);
    RUN_TEST(test_two_birthdates_with_same_year_month_and_day);
    RUN_TEST(test_two_birthdates_with_same_year_and_month_but_different_day);
    RUN_TEST(test_two_birthdates_with_same_month_and_day_but_different_year);
    RUN_TEST(test_two_birthdates_with_same_year_but_different_month_and_day);
    RUN_TEST(test_two_birthdates_with_different_year_month_and_day);
    RUN_TEST(test_multiple_birthdates_without_shared_birthday);
    RUN_TEST(test_multiple_birthdates_with_one_shared_birthday);
    RUN_TEST(test_multiple_birthdates_with_more_than_one_shared_birthday);
    RUN_TEST(test_generate_requested_number_of_birthdates);
    RUN_TEST(test_years_are_not_leap_years);
    RUN_TEST(test_months_are_random);
    RUN_TEST(test_days_are_random);
    RUN_TEST(test_for_one_person);
    RUN_TEST(test_among_ten_people);
    RUN_TEST(test_among_twentythree_people);
    RUN_TEST(test_among_seventy_people);
    RUN_TEST(test_same_seed_gives_the_same_birthdates);
    RUN_TEST(test_different_seeds_give_different_birthdates);
    RUN_TEST(test_birthdays_are_random);
    RUN_TEST(test_years_are_random);
    RUN_TEST(test_years_months_and_days_are_independent);
    RUN_TEST(test_years_and_birthdays_are_independent);
    RUN_TEST(test_random_groups_share_a_birthday_as_often_as_expected);
    return UNITY_END();
}
