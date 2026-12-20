# Instructions append

## Functions

In this track you implement three functions.

```c
typedef struct {
    uint8_t day;   // 1..31
    uint8_t month; // 1..12
    uint16_t year;
} birthdate_t;

bool shared_birthday(const birthdate_t *birthdates, size_t count);
void random_birthdates(birthdate_t *dest, size_t count, uint32_t seed);
double estimated_probability_of_shared_birthday(size_t group_size, uint32_t seed);
```

A `birthdate_t` occupies four bytes: the day at offset 0, the month at offset 1, and the year at offset 2.

`shared_birthday` returns whether at least two of the `count` birthdates have the same month and day.

`random_birthdates` writes `count` random birthdates to `dest`.

`estimated_probability_of_shared_birthday` generates many groups of `group_size` random birthdates, and finds the percentage of those groups in which at least two people share a birthday.
It returns that percentage as a double-precision floating-point number, from 0.0 to 100.0.
Generate at least 10,000 groups, so that the estimate is precise enough for the tests.

## Random birthdates

Each birthdate must be chosen independently of the others, with every date from January 1, 1901 to December 31, 2099 equally likely, leaving out the leap years.

## Seeds

The tests supply a `seed` for [pseudorandom number generation][prng]. The same seed must always produce the same birthdates.

## Tests

The random birthdates are checked for validity, and their distribution is checked with [chi-squared tests][chi-squared-test].

The thresholds are chosen so that a valid solution has less than one chance in a thousand of failing.

[prng]: https://en.wikipedia.org/wiki/Pseudorandom_number_generator
[chi-squared-test]: https://en.wikipedia.org/wiki/Pearson%27s_chi-squared_test
