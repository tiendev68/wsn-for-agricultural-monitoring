#include "main.h"
#include <stdlib.h>
#include <math.h>

#include "network.c"

// --- Cau hinh giao thuc ---
#define P 0.33              // To la CH mong muon (33%)
#define TOTAL_NODES 3
#define MAX_ROUNDS (1/P)

typedef enum {
    SETUP_PHASE,
    STEADY_PHASE,
    WAIT_NEXT_ROUND
} LEACH_State;

// --- Bien trang thai ---
LEACH_State currentState = SETUP_PHASE;
uint16_t roundCounter = 0;
uint8_t isCH = 0;           // 1 neu la Cluster Head, 0 neu l� nut thuong
uint8_t hasBeenCH = 0;      // �anh dau neu da l�m CH trong chu ki 1/P

// --- H�m ngau nhien ---
uint32_t LFSR_Random(void) {
    static uint32_t lfsr = 0xACE1u ^ NODE_ID; // Gi� tri khoi tao bat ki kh�c 0
    uint32_t bit;
    
    bit  = ((lfsr >> 0) ^ (lfsr >> 2) ^ (lfsr >> 3) ^ (lfsr >> 5) ) & 1;
    lfsr =  (lfsr >> 1) | (bit << 15);
    
    return lfsr;
}

float get_random_value() {
    return (float)(LFSR_Random() % 1000) / 1000.0f;
}

// C�ng thuc tinh nguong T(n)
float calculate_threshold(int r) {
    if (hasBeenCH) return 0; 
    return P / (1.0 - P * (r % (int)(1/P)));
}

void setup_phase() {
    float threshold = calculate_threshold(roundCounter);
    float randVal = get_random_value();

    if (randVal < threshold) {
        isCH = 1;
        hasBeenCH = 1;
        // Gui tin nhan quang ba: "Toi l� CH" qua LoRa/RF
    } else {
        isCH = 0;
        // L?ng nghe tin nh?n t? c�c CH kh�c d? gia nh?p c?m
    }
}

void steady_state_phase() {
    if (isCH) {
        // 1. Nh?n d? li?u t? c�c n�t th�nh vi�n (TDMA)
        // 2. N�n/T?ng h?p d? li?u (Aggregation)
        // 3. G?i v? Gateway (Long range)
        HAL_GPIO_TogglePin(GPIOB, GPIO_PIN_0); // Nh�y LED b�o hi?u dang truy?n
    } else {
        // 1. �?c c?m bi?n (Nhi?t d?, d? ?m...)
        // 2. Ch? d?n slot TDMA c?a m�nh
        // 3. G?i d? li?u cho CH
    }
}
