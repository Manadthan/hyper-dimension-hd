/* Le multiplieur et le diviseur câblés du SA-1 ($2250 à $230A), tels que les routines s'en servent. */
#ifndef HD_SA1_ARITHMETIC_H
#define HD_SA1_ARITHMETIC_H

#include <stdint.h>

/* Produit signé de deux nombres de 16 bits, dont le second a 8 bits après la virgule : octets 1 et 2 du résultat ($2307). */
static inline uint16_t sa1_scale(uint16_t value, uint16_t ratio)
{
    return (uint16_t)((uint32_t)((int16_t)value * (int32_t)(int16_t)ratio) >> 8);
}

/* Quotient d'un nombre signé par un nombre sans signe non nul, arrondi vers le bas ($2306). */
static inline uint16_t sa1_quotient(uint16_t value, uint16_t divisor)
{
    int32_t left = (int16_t)value, rest = left % divisor;
    return (uint16_t)((left - (rest < 0 ? rest + divisor : rest)) / divisor);
}

#endif
