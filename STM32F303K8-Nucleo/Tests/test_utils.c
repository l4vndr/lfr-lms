#include "test_common.h"
#include "utils.h"

int main(void) {
    CHECK_INT(clamp(-5, 0, 10), 0);
    CHECK_INT(clamp(15, 0, 10), 10);
    CHECK_INT(clamp(5, 0, 10), 5);
    CHECK_INT(clamp(-1, -3, 3), -1);
    CHECK_INT(clamp(4, -3, 3), 3);

    CHECK_INT(map_val(5, 0, 10, 0, 100), 50);
    CHECK_INT(map_val(0, 0, 1023, 0, 1000), 0);
    CHECK_INT(map_val(1023, 0, 1023, 0, 1000), 1000);
    CHECK_INT(map_val(25, 0, 100, 0, 4), 1);
    CHECK_INT(map_val(50, 0, 100, 100, 0), 50);

    TEST_SUMMARY();
}
