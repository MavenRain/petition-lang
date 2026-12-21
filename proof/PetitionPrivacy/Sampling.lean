import PetitionPrivacy.Profile
import PetitionPrivacy.Score

/-!
Count the uniform 31-bit word strings on which a bounded rejection
sampler runs out. A list specifies which accepted words must be nonzero.
No binomial evaluation or floating point arithmetic is needed.
-/

namespace PetitionPrivacy.PTZ4.Sampling

inductive Draw where
  | field
  | nonzero

def successes : Draw → Nat
  | .field => modulus
  | .nonzero => modulus - 1

def rejects (d : Draw) := 2 ^ 31 - successes d

theorem wordBounds : ∀ d, rejects d ≤ 2 ^ 27 ∧ successes d ≤ 2 ^ 31
  | .field => of_decide_eq_true rfl
  | .nonzero => of_decide_eq_true rfl

/-- On rejection retry the same draw. Once the list is empty no suffix
can cause exhaustion. -/
def failed : Nat → List Draw → Nat
  | _words, [] => 0
  | 0, _d :: _ds => 1
  | a + 1, d :: ds => failed a (d :: ds) * rejects d + failed a ds * successes d

def exhaust (words : Nat) (ds : List Draw) : Score :=
  fun r => failed words ds * 2 ^ (1024 + r) / 2 ^ (31 * words)

private theorem branch {x d e count b : Nat}
    (prev : x * 2 ^ d ≤ 2 ^ e) (words : count ≤ 2 ^ b) :
    x * count * 2 ^ (d + 4) ≤ 2 ^ (e + (b + 4)) :=
  calc
    x * count * 2 ^ (d + 4) = x * count * (2 ^ d * 2 ^ 4) :=
      congrArg (x * count * ·) (Nat.pow_add ..)
    _ = x * 2 ^ d * (count * 2 ^ 4) := Nat.mul_mul_mul_comm ..
    _ ≤ 2 ^ e * (2 ^ b * 2 ^ 4) := Nat.mul_le_mul prev (Nat.mul_le_mul_right _ words)
    _ = 2 ^ e * 2 ^ (b + 4) := congrArg (2 ^ e * ·) (Nat.pow_add ..).symm
    _ = 2 ^ (e + (b + 4)) := (Nat.pow_add ..).symm

private theorem combine {x y d e : Nat}
    (l : x * 2 ^ d ≤ 2 ^ e) (r : y * 2 ^ d ≤ 2 ^ e) :
    (x + y) * 2 ^ d ≤ 2 ^ (e + 1) :=
  calc
    (x + y) * 2 ^ d = x * 2 ^ d + y * 2 ^ d := Nat.add_mul ..
    _ ≤ 2 ^ e + 2 ^ e := Nat.add_le_add l r
    _ = 2 ^ e * 2 := (Nat.mul_two ..).symm
    _ = 2 ^ (e + 1) := (Nat.pow_succ ..).symm

private theorem noneLeft : ∀ a, failed a [] = 0
  | 0 => rfl
  | _n + 1 => rfl

theorem count : ∀ a ds,
    failed a ds * 2 ^ (4 * (a + 1)) ≤ 2 ^ (32 * a + 4 * ds.length)
  | a, [] => Nat.le_trans (Nat.le_of_eq
      ((congrArg (· * 2 ^ (4 * (a + 1))) (noneLeft a)).trans (Nat.zero_mul _)))
      (Nat.zero_le _)
  | 0, _d :: ds =>
    Nat.le_trans (Nat.le_of_eq (Nat.one_mul _))
      (Nat.pow_le_pow_right (Nat.zero_lt_succ 1)
        (Nat.le_trans (Nat.le_add_left 4 (4 * ds.length)) (Nat.le_add_left _ 0)))
  | a + 1, d :: ds =>
    let reject := branch (count a (d :: ds)) (wordBounds d).1
    let accept := branch (count a ds) (wordBounds d).2
    let eq : 32 * a + 4 * (d :: ds).length + 32 = 32 * (a + 1) + 4 * (d :: ds).length :=
      Nat.add_right_comm (32 * a) _ 32
    Eq.mpr (congrArg (fun e => failed (a + 1) (d :: ds) * 2 ^ (4 * (a + 2)) ≤ 2 ^ e)
      eq.symm) (combine reject accept)

private theorem shift {x d e t b : Nat}
    (h : x * 2 ^ d ≤ 2 ^ e) (ok : e + b ≤ t + d) : x * 2 ^ b ≤ 2 ^ t :=
  Nat.le_of_mul_le_mul_right (calc
    x * 2 ^ b * 2 ^ d = x * 2 ^ d * 2 ^ b := Nat.mul_right_comm ..
    _ ≤ 2 ^ e * 2 ^ b := Nat.mul_le_mul_right _ h
    _ = 2 ^ (e + b) := (Nat.pow_add ..).symm
    _ ≤ 2 ^ (t + d) := Nat.pow_le_pow_right (Nat.zero_lt_succ 1) ok
    _ = 2 ^ t * 2 ^ d := Nat.pow_add ..)
    (Nat.pow_pos_iff.mpr (.inl (Nat.zero_lt_succ 1)))

/-- The right side of the premise minus `32*a + 4*ds.length`
is the exponent `4*(a - ds.length + 1) - a` for feasible schedules. -/
theorem tail {a : Nat} {ds : List Draw} {b : Fin 1025}
    (ok : 32 * a + 4 * ds.length + b.val ≤ 31 * a + 4 * (a + 1)) :
    AtMost (exhaust a ds) (unitCost b) :=
  fun r =>
    let h := shift (count a ds) ok
    let split : b.val + (1024 - b.val + r) = 1024 + r :=
      (Nat.add_assoc ..).symm.trans
        (congrArg (· + r) (Nat.add_sub_of_le (Nat.le_of_lt_succ b.isLt)))
    Nat.div_le_of_le_mul (calc
      failed a ds * 2 ^ (1024 + r)
          = failed a ds * 2 ^ (b.val + (1024 - b.val + r)) :=
        congrArg (fun z => failed a ds * 2 ^ z) split.symm
      _ = failed a ds * (2 ^ b.val * 2 ^ (1024 - b.val + r)) :=
        congrArg (failed a ds * ·) (Nat.pow_add ..)
      _ = failed a ds * 2 ^ b.val * 2 ^ (1024 - b.val + r) := (Nat.mul_assoc ..).symm
      _ ≤ 2 ^ (31 * a) * 2 ^ (1024 - b.val + r) := Nat.mul_le_mul_right _ h
      _ = 2 ^ (31 * a) * (unitCost b * 2 ^ r) :=
        congrArg (2 ^ (31 * a) * ·) (Nat.pow_add ..))

end PetitionPrivacy.PTZ4.Sampling
