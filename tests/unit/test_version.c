#include <ito/ito.h>
#include <unity.h>

// for unity
void setUp(void) {}
void tearDown(void) {}

static void test_version(void) {
    TEST_ASSERT_EQUAL_STRING(ITO_EXPECTED_VERSION, ito_version());
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_version);
    return UNITY_END();
}
