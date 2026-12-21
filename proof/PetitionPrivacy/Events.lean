import PetitionPrivacy.Score

namespace PetitionPrivacy

abbrev Event (Ω : Type) := Ω → Prop

/-- The probability laws needed for the bad-event calculation. Extending
an event by a set of mass at most b costs at most b, without independence.
These laws apply at every precision, even for non-dyadic probabilities. -/
structure Probability (Ω : Type) where
  mass : Event Ω → Score
  empty : AtMost (mass (fun (_outcome : Ω) => False)) 0
  cover : ∀ {a b extra : Event Ω} {cost : Nat},
    (∀ w, a w → b w ∨ extra w) → AtMost (mass extra) cost →
    ∀ r, mass a r ≤ mass b r + cost * 2 ^ r

theorem Probability.monotone {Ω : Type} (p : Probability Ω) {a b : Event Ω}
    (sub : ∀ w, a w → b w) (r : Nat) : p.mass a r ≤ p.mass b r :=
  let inclusion := p.cover (a := a) (b := b) (fun w h => .inl (sub w h)) p.empty r
  Nat.le_trans inclusion (Nat.le_of_eq (congrArg (p.mass b r + ·) (Nat.zero_mul _)))

/-- A set of exceptional outcomes with a proved mass bound. -/
structure ExceptionSet {Ω : Type} (p : Probability Ω) (cost : Nat) where
  event : Event Ω
  bound : AtMost (p.mass event) cost

namespace ExceptionSet

variable {Ω : Type} {p : Probability Ω} {a b : Nat}

def union (s : ExceptionSet p a) (t : ExceptionSet p b) : ExceptionSet p (a + b) where
  event w := s.event w ∨ t.event w
  bound r := calc
    p.mass (fun w => s.event w ∨ t.event w) r
        ≤ p.mass s.event r + b * 2 ^ r := p.cover (fun _w h => h) t.bound r
    _ ≤ a * 2 ^ r + b * 2 ^ r := Nat.add_le_add_right (s.bound r) _
    _ = (a + b) * 2 ^ r := (Nat.add_mul ..).symm

/-- No exchangeability or independence of the slots is required. -/
def slots : (n : Nat) → (Fin n → ExceptionSet p a) → ExceptionSet p (n * a)
  | 0, _events => ⟨fun (_outcome : Ω) => False, (Nat.zero_mul a).symm ▸ p.empty⟩
  | n + 1, events =>
    let u := (slots n (fun i => events i.succ)).union (events 0)
    ⟨u.event, (Nat.succ_mul n a).symm ▸ u.bound⟩

theorem slotsCover : ∀ (n : Nat) (events : Fin n → ExceptionSet p a)
    (i : Fin n) (w : Ω), (events i).event w → (slots n events).event w
  | 0, _events, i, _w => Fin.elim0 i
  | n + 1, events, i, w =>
    Fin.cases (fun h => Or.inr h)
      (fun j h => Or.inl (slotsCover n (fun k => events k.succ) j w h)) i

theorem difference (bad : ExceptionSet p a) {first second : Event Ω}
    (same : ∀ w, (first w ↔ second w) ∨ bad.event w) :
    Close (p.mass first) (p.mass second) a :=
  fun r =>
    ⟨p.cover (fun w h => (same w).elim (fun eq => .inl (eq.mp h)) Or.inr) bad.bound r,
     p.cover (fun w h => (same w).elim (fun eq => .inl (eq.mpr h)) Or.inr) bad.bound r⟩

end ExceptionSet
end PetitionPrivacy
