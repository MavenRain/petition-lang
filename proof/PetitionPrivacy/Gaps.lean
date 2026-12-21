import PetitionPrivacy.Units
import PetitionPrivacy.Interpolation

/-! Distinct powers of the chosen root have invertible differences. -/

namespace PetitionPrivacy.PTZ4.Domain

private theorem twice (n : Nat) : 2 ^ (n + 1) = 2 ^ n + 2 ^ n :=
  (Nat.pow_succ ..).trans (Nat.mul_two _)

private theorem descend {x : Field} {n : Nat} (h : power x (2 ^ (n + 1)) = -1) :
    power (x * x) (2 ^ n) = -1 :=
  (squarePower ..).trans
    ((powerAdd ..).symm.trans ((congrArg (power x) (twice n).symm).trans h))

private def middle {x : Field} {n : Nat} (h : power x n = -1) {j : Nat} (eq : j = n) :
    UnitAt (-1 + power x j) :=
  UnitAt.minusTwo.transport (congrArg (-1 + ·) ((congrArg (power x) eq).trans h).symm)

private theorem afterHalf {x : Field} {n : Nat} (h : power x n = -1)
    {j : Nat} (le : n ≤ j) : -(1 + power x (j - n)) = -1 + power x j :=
  let y := power x (j - n)
  let e : -y = power x j := calc
    -y = y * -1 := (UnitAt.mulMinusOne _).symm
    _ = y * power x n := congrArg (y * ·) h.symm
    _ = power x (j - n + n) := (powerAdd ..).symm
    _ = power x j := congrArg (power x) (Nat.sub_add_cancel le)
  (Field.negAdd ..).trans (congrArg (-1 + ·) e)

/-- Square the root to halve the domain. Each required nonzero
exponent below the midpoint supplies both signs, one for each half.
At the midpoint the difference is -2. -/
def gapFromOne : ∀ n (x : Field), power x (2 ^ n) = -1 →
    ∀ j, 0 < j → j < 2 ^ (n + 1) → UnitAt (-1 + power x j)
  | 0, _x, h, _j, pos, lt => middle h (Nat.le_antisymm (Nat.le_of_lt_succ lt) pos)
  | n + 1, x, h, j, pos, lt =>
    let both := fun i (positive : 0 < i) (less : i < 2 ^ (n + 1)) =>
      UnitAt.factors (power x i) ((gapFromOne n (x * x) (descend h) i positive less).transport
        (congrArg (-1 + ·) (squarePower x i)))
    if low : j < 2 ^ (n + 1) then (both j pos low).1
    else if high : 2 ^ (n + 1) < j then
      let le := Nat.le_of_lt high
      let bound : j < 2 ^ (n + 1) + 2 ^ (n + 1) :=
        Nat.lt_of_lt_of_eq lt (twice (n + 1))
      let u := both (j - 2 ^ (n + 1)) (Nat.sub_pos_of_lt high)
        (Nat.sub_lt_left_of_lt_add le bound)
      u.2.neg.transport (afterHalf h le)
    else middle h (Nat.le_antisymm (Nat.le_of_not_gt high) (Nat.le_of_not_gt low))

abbrev Exponent := Fin (2 ^ 16)

private def rootPower (i : Exponent) : UnitAt (power root i.val) :=
  let f := (powerAdd root i.val (2 ^ 16 - i.val)).symm.trans
    ((congrArg (power root) (Nat.add_sub_of_le (Nat.le_of_lt i.isLt))).trans period)
  (UnitAt.one.transport f.symm).left

private def ordered (i j : Exponent) (h : i.val < j.val) :
    UnitAt (-power root i.val + power root j.val) :=
  let u := gapFromOne 15 root halfway (j.val - i.val) (Nat.sub_pos_of_lt h)
    (Nat.lt_of_le_of_lt (Nat.sub_le ..) j.isLt)
  let eq := (powerAdd root i.val (j.val - i.val)).symm.trans
    (congrArg (power root) (Nat.add_sub_of_le (Nat.le_of_lt h)))
  ((rootPower i).times u).transport ((Field.mulAdd ..).trans
    (congr (congrArg (fun a b : Field => a + b) (UnitAt.mulMinusOne _)) eq))

def gap (i j : Exponent) (h : i ≠ j) :
    UnitAt (-power root i.val + power root j.val) :=
  if lt : i.val < j.val then ordered i j lt
  else
    let gt : j.val < i.val := Nat.lt_of_not_ge
      (fun le => h (Fin.ext (Nat.le_antisymm le (Nat.le_of_not_gt lt))))
    UnitAt.opposite _ _ (ordered j i gt)

def nodes {n : Nat} (index : Fin n → Exponent)
    (distinct : ∀ i j, index i = index j → i = j) : Nodes n where
  point i := power root (index i).val
  inverse i j h := (gap (index i) (index j) (fun eq => h (distinct i j eq))).inv
  law i j h := (gap (index i) (index j) (fun eq => h (distinct i j eq))).law

end PetitionPrivacy.PTZ4.Domain
