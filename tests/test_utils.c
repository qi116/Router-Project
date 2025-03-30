#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <assert.h>
#include <stdlib.h>


uint16_t ones_complement_checksum(const void *data, int data_len);



void run_test(const char *test_name, uint8_t *data, int len, uint16_t expected) {
    uint16_t result = ones_complement_checksum(data, len);
    printf("%s: Checksum = 0x%04X (Expected: 0x%04X) %s\n", 
        test_name, result, expected, (result == expected) ? "✅" : "❌");
    assert(result == expected); // Ensure correctness
}

int main() {

    // https://www.calculator.net/hex-calculator.html?number1=1234&c2op=%2B&number2=5678&calctype=op&x=Calculate
    // https://tomeko.net/online_tools/inv.php?lang=en
    uint8_t empty_data[] = {};
    run_test("Test 1 - Empty Data", empty_data, 0, 0xFFFF);

    // 0x1234 + 0x5678 = 0x68AC, ~0x68AC = 0x9753
    uint8_t even_data[] = {0x12, 0x34, 0x56, 0x78}; // 0x1234 + 0x5678 = 0x68AC, ~0x68AC = 0x9753
    run_test("Test 2 - Even Length", even_data, sizeof(even_data), 0x9753);

     // 0xABCD + 0xEF00 = 0x19ACD, 0x9ACD + 0x1 =  9ACE, ~0x9ACE = 0x6522 
    uint8_t odd_data[] = {0xAB, 0xCD, 0xEF}; // 0xABCD + 0xEF00 = 0x9ADD, ~0x9ADD = 0x6531
    run_test("Test 3 - Odd Length", odd_data, sizeof(odd_data), 0x6531);

    uint8_t all_zeros[] = {0x00, 0x00, 0x00, 0x00};
    run_test("Test 4 - All Zeros", all_zeros, sizeof(all_zeros), 0xFFFF);

    uint8_t all_ones[] = {0xFF, 0xFF, 0xFF, 0xFF};
    run_test("Test 5 - All Ones", all_ones, sizeof(all_ones), 0xFFFF);

    uint8_t backwards_data[] = {0xFE, 0xDC, 0xAB, 0x98};
    run_test("Test 6 - All Ones", backwards_data, sizeof(backwards_data), 0x558A);


    // Test that will overflow past an unsigned integer. Probably won't happen for a packet, but nice sanity check
    unsigned int ADDING_CONST = 0xFEFE;
    unsigned long total = ADDING_CONST * ((unsigned long)100000); // 5080000000
    //unsigned int result = 0;

    int ARR_SIZE = (total / ADDING_CONST) * sizeof(unsigned int);
    uint8_t *arr = malloc(ARR_SIZE);
    if (!arr) {
        printf("Memory allocation failed\n");
        return 1;
    }
    unsigned long index = 0;
    // This overflow an end up being 25400000
    for (unsigned long i = 0; i < total; i += ADDING_CONST) {
        //result += ADDING_CONST;
        arr[index++] = 0xFE; // Store 0xFE in the array
        arr[index++] = 0xFE;  
    }
    // Uncomment this line to get verification on this test case
    //printf("Final result (after overflow): %u\n", result);
    run_test("Test 7 - Big Data", arr, ARR_SIZE, 0x2829);
    free(arr);
    return 0;

}