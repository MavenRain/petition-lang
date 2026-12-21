import PetitionPrivacy.Reindex

namespace PetitionPrivacy

theorem xorTwice {n : Nat} (mask x : BitVec n) : mask ^^^ (mask ^^^ x) = x :=
  (BitVec.xor_assoc mask mask x).symm.trans
    ((congrArg (fun z => z ^^^ x) BitVec.xor_self).trans BitVec.zero_xor)

def xorMask {n : Nat} (mask : BitVec n) : Permutation (BitVec n) :=
  ⟨(mask ^^^ ·), (mask ^^^ ·), xorTwice mask, xorTwice mask⟩

namespace PTZ4

inductive Mode where
  | publicResult
  | committed
  | predicate

def Mode.columns : Mode → Nat
  | .committed => 311
  | .publicResult => 156
  | .predicate => 156

abbrev modulus := 2013265921
def k := 4096
def points := 32768
def queries := 1024
def lanes := 16
def checks := 56
def passes := 2
def rounds := 48
def bits := 64
def fixedRows := bits * rounds
def freeRows := k - fixedRows
def hidden := points - queries
def maxAttempts := 2 ^ 32

abbrev Field := Fin modulus
abbrev Seed := BitVec (80 * 8)
abbrev Identifier := BitVec (224 * 8)
abbrev Lane := Fin lanes
abbrev Query := Fin queries
abbrev Column (m : Mode) := Fin m.columns
abbrev Trace (m : Mode) := Fin fixedRows → Column m → Field
abbrev Free (m : Mode) := Fin freeRows → Column m → Field
abbrev Open (m : Mode) := Query → Column m → Field

/-- Coordinates in the two response spaces. For a zero-sum polynomial
omit the constant coefficient, reconstructed as -F[K] - F[2K]. -/
abbrev Low := Fin k → Field
abbrev ZeroSum := Fin (3 * k - 1) → Field
abbrev Responses := Lane → Low × ZeroSum
abbrev Local := Lane → Field × Field
abbrev VectorAt (m : Mode) := (Column m → Field) × Local
abbrev Tag := Fin checks → Field
abbrev Record (m : Mode) := VectorAt m × Tag

theorem dimensions :
    fixedRows = 3072 ∧ freeRows = queries ∧ points = 32 * queries ∧
    Mode.committed.columns + 2 * lanes = 343 ∧
    Mode.publicResult.columns + 2 * lanes = 188 ∧
    Mode.predicate.columns + 2 * lanes = 188 :=
  of_decide_eq_true rfl

namespace Field

theorem assoc (x y z : Field) : x + (y + z) = x + y + z :=
  Fin.ext ((Nat.add_mod_mod x.val (y.val + z.val) modulus).trans
    ((congrArg (· % modulus) (Nat.add_assoc ..).symm).trans
      (Nat.mod_add_mod (x.val + y.val) modulus z.val).symm))

theorem cancel (x : Field) : -x + x = 0 :=
  Fin.ext (calc
    ((modulus - x.val) % modulus + x.val) % modulus
        = (modulus - x.val + x.val) % modulus := Nat.mod_add_mod ..
    _ = modulus % modulus :=
      congrArg (· % modulus) (Nat.sub_add_cancel (Nat.le_of_lt x.isLt))
    _ = 0 := Nat.mod_self modulus)

theorem comm (x y : Field) : x + y = y + x :=
  Fin.ext (congrArg (· % modulus) (Nat.add_comm x.val y.val))

def shift (a : Field) : Permutation Field where
  forward x := a + x
  backward x := -a + x
  left x := (assoc ..).trans ((congrArg (· + x) (cancel a)).trans (Fin.zero_add x))
  right x := (assoc ..).trans
    ((congrArg (· + x) ((comm ..).trans (cancel a))).trans (Fin.zero_add x))

end Field

/-- An accepted scale, supplied with its multiplicative inverse. -/
structure Scale where
  c : Field
  inv : Field
  inverse : inv * c = 1

def Scale.times (s : Scale) : Permutation Field where
  forward x := s.c * x
  backward x := s.inv * x
  left x := (Fin.mul_assoc ..).symm.trans
    ((congrArg (· * x) s.inverse).trans (Fin.one_mul x))
  right x := (Fin.mul_assoc ..).symm.trans
    ((congrArg (· * x) ((Fin.mul_comm ..).trans s.inverse)).trans (Fin.one_mul x))

end PTZ4
end PetitionPrivacy
