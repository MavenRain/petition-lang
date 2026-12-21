import PetitionPrivacy.Reindex

/-!
A real acceptance probability p is represented by the values
floor(p * 2^(1024 + r)) for *every* natural r. Error allowances are
integers in units of 2^-1024. Increasing r arbitrarily avoids a
rounding charge, even for a test with non-rational acceptance.
-/

namespace PetitionPrivacy

abbrev Score := Nat → Nat

def unitCost (bits : Fin 1025) := 2 ^ (1024 - bits.val)

def AtMost (x : Score) (cost : Nat) : Prop :=
  ∀ r, x r ≤ cost * 2 ^ r

def Close (x y : Score) (cost : Nat) : Prop :=
  ∀ r, x r ≤ y r + cost * 2 ^ r ∧ y r ≤ x r + cost * 2 ^ r

namespace Close

variable {x y z : Score} {a b : Nat}

theorem refl (x : Score) (a : Nat) : Close x x a :=
  fun _ => ⟨Nat.le_add_right _ _, Nat.le_add_right _ _⟩

theorem symm (h : Close x y a) : Close y x a :=
  fun r => ⟨(h r).2, (h r).1⟩

theorem ofEq (h : x = y) : Close x y 0 :=
  h ▸ refl x 0

theorem weaken (h : Close x y a) (le : a ≤ b) : Close x y b :=
  fun r =>
    let mul := Nat.mul_le_mul_right (2 ^ r) le
    ⟨Nat.le_trans (h r).1 (Nat.add_le_add_left mul _),
     Nat.le_trans (h r).2 (Nat.add_le_add_left mul _)⟩

private theorem chain {u v w : Nat} (r : Nat)
    (h : u ≤ v + a * 2 ^ r) (g : v ≤ w + b * 2 ^ r) :
    u ≤ w + (a + b) * 2 ^ r :=
  calc
    u ≤ w + b * 2 ^ r + a * 2 ^ r := Nat.le_trans h (Nat.add_le_add_right g _)
    _ = w + (b * 2 ^ r + a * 2 ^ r) := Nat.add_assoc ..
    _ = w + (a * 2 ^ r + b * 2 ^ r) := congrArg (w + ·) (Nat.add_comm ..)
    _ = w + (a + b) * 2 ^ r := congrArg (w + ·) (Nat.add_mul ..).symm

theorem trans (h : Close x y a) (g : Close y z b) : Close x z (a + b) :=
  fun r => ⟨chain r (h r).1 (g r).1,
    (Nat.add_comm b a) ▸ chain r (g r).2 (h r).2⟩

theorem bound (h : Close x y a) (g : AtMost y b) : AtMost x (a + b) :=
  fun r => calc
    x r ≤ b * 2 ^ r + a * 2 ^ r := Nat.le_trans (h r).1 (Nat.add_le_add_right (g r) _)
    _ = a * 2 ^ r + b * 2 ^ r := Nat.add_comm ..
    _ = (a + b) * 2 ^ r := (Nat.add_mul ..).symm

end Close

/-- A common draw cannot increase a uniform bound on the conditional
difference. This is the only inequality required of an expectation. -/
structure Average (Ω : Type) where
  mean : (Ω → Score) → Score
  convex : ∀ {f g : Ω → Score} {cost : Nat}, (∀ w, Close (f w) (g w) cost) →
    Close (mean f) (mean g) cost

/-- Fresh uniform finite draws also permit arbitrary bijective relabeling. -/
structure Fresh (Ω : Type) extends Average Ω where
  rename : ∀ (e : Permutation Ω) (f : Ω → Score), mean (f ∘ e.forward) = mean f

def Fresh.uniform {Ω : Type} (m : Fresh Ω) : Uniform Ω Score :=
  ⟨m.mean, m.rename⟩

theorem Coupling.closeMeans {Ω V : Type} {real sim : Ω → V}
    (c : Coupling real sim) (u : Fresh Ω) {test : V → Score} {f : Ω → Score}
    {a : Nat} (ih : ∀ x, Close (f x) (test (real x)) a) :
    Close (u.mean f) (u.mean (test ∘ sim)) a :=
  Eq.mp (congrArg (fun y => Close (u.mean f) y a) (c.equalMeans u.uniform test))
    (u.convex (g := test ∘ real) ih)

end PetitionPrivacy
