#pragma once
namespace teleport_logistics
{
// Compare numeric runs without conversion/overflow; leading zeros are a stable
// secondary order. Non-numeric characters use the caller's case-folding function.
template<class Char, class Fold>
int NaturalCompare(const Char *A, const Char *B, Fold Lower)
{
    const auto Digit = [](Char C) { return C >= Char('0') && C <= Char('9'); };
    while (*A && *B)
    {
        if (Digit(*A) && Digit(*B))
        {
            const Char *EndA = A, *EndB = B;
            while (Digit(*EndA)) ++EndA;
            while (Digit(*EndB)) ++EndB;
            const Char *StartA = A, *StartB = B;
            while (StartA < EndA && *StartA == Char('0')) ++StartA;
            while (StartB < EndB && *StartB == Char('0')) ++StartB;
            if (EndA - StartA != EndB - StartB)
                return EndA - StartA < EndB - StartB ? -1 : 1;
            for (; StartA < EndA; ++StartA, ++StartB)
                if (*StartA != *StartB) return *StartA < *StartB ? -1 : 1;
            if (EndA - A != EndB - B)
                return EndA - A < EndB - B ? -1 : 1;
            A = EndA; B = EndB;
            continue;
        }
        const auto X = Lower(*A++), Y = Lower(*B++);
        if (X != Y) return X < Y ? -1 : 1;
    }
    return *A ? 1 : *B ? -1 : 0;
}
}
