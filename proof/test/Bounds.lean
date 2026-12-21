import PetitionPrivacy.Budget

open PetitionPrivacy.PTZ4.Budget

-- Compared in Makefile as exact decimal integers against proof/Bounds.lang:
-- first four with closed definitions (lifetime, simulation197, comparison196,
-- comparison192), last two with parameterized charge and comparison calls.
#eval nativeTotal
#eval 32 * nativeTotal
#eval 16 * (2 * nativeTotal)
#eval nativeComparison
#eval nativeCharge 0 0 0
#eval nativeTotal + 2 ^ 62 + nativeCharge 1 2 3
