#include <stdio.h>
#include "System.h"
#include "Debug.h"

int main() {
    Debug_init();
    System_init();

    while (1) {
        System_loop();
    }
}
