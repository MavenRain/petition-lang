import PetitionPrivacy.Sampling

/-!
Uniform 31-bit words. Sum over the actual inputs of the rejection
sampler, then prove the recurrence used by the lifetime bound.
-/

namespace PetitionPrivacy.PTZ4.Sampling

abbrev Word := Fin (2 ^ 31)

def first : Draw → Nat
  | .field => 0
  | .nonzero => 1

def admits (d : Draw) (w : Word) : Bool :=
  decide (first d ≤ w.val ∧ w.val < modulus)

def advance : List Draw → Word → List Draw
  | [], (_w : Word) => []
  | d :: ds, w => if admits d w then ds else d :: ds

def refused (ds : List Draw) : List Word → Bool
  | [] => !ds.isEmpty
  | w :: ws => refused (advance ds w) ws

private def subtotal (f : Nat → Nat) : Nat → Nat
  | 0 => 0
  | n + 1 => subtotal f n + f n

private theorem block (f : Nat → Nat) (start v : Nat) :
    ∀ len, (∀ i, start ≤ i → i < start + len → f i = v) →
      subtotal f (start + len) = subtotal f start + v * len
  | 0, (_same : ∀ i, start ≤ i → i < start + 0 → f i = v) => rfl
  | len + 1, same =>
    let ih := block f start v len (fun i lo hi => same i lo (Nat.lt_succ_of_lt hi))
    let last := same (start + len) (Nat.le_add_right ..) (Nat.lt_succ_self _)
    (congr (congrArg Nat.add ih) last).trans
      ((Nat.add_assoc ..).trans (congrArg (subtotal f start + ·) (Nat.mul_succ v len).symm))

private def word (i : Nat) : Word :=
  ⟨i % 2 ^ 31, Nat.mod_lt _ (of_decide_eq_true rfl)⟩

def sumWords (f : Word → Nat) := subtotal (f ∘ word) (2 ^ 31)

private theorem interval {a b x : Nat} {f : Word → Nat}
    (lo : a ≤ b) (hi : b ≤ 2 ^ 31)
    (fixed : ∀ w : Word, a ≤ w.val → w.val < b → f w = x) :
    subtotal (f ∘ word) b = subtotal (f ∘ word) a + x * (b - a) :=
  let split := Nat.add_sub_of_le lo
  (congrArg (subtotal (f ∘ word)) split.symm).trans
    (block (f ∘ word) a x (b - a) fun i l h =>
      let lt : i < b := split ▸ h
      let eq : (word i).val = i := Nat.mod_eq_of_lt (Nat.lt_of_lt_of_le lt hi)
      fixed (word i) (eq.symm ▸ l) (eq.symm ▸ lt))

private theorem lower : ∀ d, first d ≤ modulus
  | .field => of_decide_eq_true rfl
  | .nonzero => of_decide_eq_true rfl

private theorem widths : ∀ d,
    first d + (2 ^ 31 - modulus) = rejects d ∧ modulus - first d = successes d
  | .field => of_decide_eq_true rfl
  | .nonzero => of_decide_eq_true rfl

/-- The interval [first, modulus) advances the sampler. Values outside
it retry the same draw, including zero for a nonzero request. -/
theorem branches (d : Draw) (retry take : Nat) :
    sumWords (fun w => if admits d w then take else retry) =
      retry * rejects d + take * successes d :=
  let f := fun w => if admits d w then take else retry
  let top : modulus ≤ 2 ^ 31 := of_decide_eq_true rfl
  let left := interval (f := f) (x := retry) (Nat.zero_le _) (Nat.le_trans (lower d) top)
    (fun (_w : Word) _lo hi => ite_eq_right (fun h => Nat.not_le_of_lt hi (of_decide_eq_true h).1))
  let mid := interval (f := f) (x := take) (lower d) top
    (fun (_w : Word) lo hi => ite_eq_left (decide_eq_true ⟨lo, hi⟩))
  let right := interval (f := f) (x := retry) top (Nat.le_refl _)
    (fun (_w : Word) lo (_hi : _w.val < 2 ^ 31) => ite_eq_right (fun h => Nat.not_lt_of_ge lo (of_decide_eq_true h).2))
  calc
    sumWords f = subtotal (f ∘ word) modulus + retry * (2 ^ 31 - modulus) := right
    _ = retry * first d + take * (modulus - first d) + retry * (2 ^ 31 - modulus) :=
      congrArg (· + retry * (2 ^ 31 - modulus)) (mid.trans
        (congrArg (· + take * (modulus - first d)) (left.trans (Nat.zero_add _))))
    _ = retry * first d + retry * (2 ^ 31 - modulus) + take * (modulus - first d) :=
      Nat.add_right_comm ..
    _ = retry * rejects d + take * successes d :=
      congr (congrArg Nat.add ((Nat.mul_add ..).symm.trans
        (congrArg (retry * ·) (widths d).1))) (congrArg (take * ·) (widths d).2)

/-- Count accepting strings of a fixed length, one 31-bit word at a time. -/
def accepted : Nat → (List Word → Bool) → Nat
  | 0, test => if test [] then 1 else 0
  | n + 1, test => sumWords fun w => accepted n (fun ws => test (w :: ws))

def probability (n : Nat) (test : List Word → Bool) : Score :=
  fun r => accepted n test * 2 ^ (1024 + r) / 2 ^ (31 * n)

private theorem zeroSum : ∀ n, subtotal (fun (_i : Nat) => 0) n = 0
  | 0 => rfl
  | n + 1 => zeroSum n

private theorem zeroWords : sumWords (fun (_w : Word) => 0) = 0 :=
  zeroSum (2 ^ 31)

private theorem empty : ∀ n, failed n [] = 0
  | 0 => rfl
  | _n + 1 => rfl

private theorem advanceCount (n : Nat) (d : Draw) (ds : List Draw) (w : Word) :
    failed n (advance (d :: ds) w) =
      if admits d w then failed n ds else failed n (d :: ds) :=
  Bool.rec (motive := fun b =>
    failed n (if b then ds else d :: ds) = if b then failed n ds else failed n (d :: ds))
    rfl rfl (admits d w)

theorem exactCount : ∀ n ds, accepted n (refused ds) = failed n ds
  | 0, [] => rfl
  | 0, _d :: _ds => rfl
  | n + 1, [] =>
    (congrArg sumWords (funext fun (_w : Word) =>
      (exactCount n []).trans (empty n))).trans zeroWords
  | n + 1, d :: ds =>
    (congrArg sumWords (funext fun w =>
      (exactCount n (advance (d :: ds) w)).trans (advanceCount n d ds w))).trans
        (branches d (failed n (d :: ds)) (failed n ds))

theorem exactProbability (n : Nat) (ds : List Draw) :
    probability n (refused ds) = exhaust n ds :=
  funext fun r => congrArg (fun x => x * 2 ^ (1024 + r) / 2 ^ (31 * n)) (exactCount n ds)

def asField (w : Word) : Option Field :=
  if h : w.val < modulus then some ⟨w.val, h⟩ else none

def fields (ws : List Word) := ws.filterMap asField

private theorem done : ∀ ws, refused [] ws = false
  | [] => rfl
  | _w :: ws => done ws

private theorem acceptsNonzero (w : Word) (h : admits .nonzero w = true) :
    ∀ d : Draw, admits d w = true
  | .field => decide_eq_true ⟨Nat.zero_le _, (of_decide_eq_true h).2⟩
  | .nonzero => h

private theorem fewer (d : Draw) (ds : List Draw) (w : Word) :
    (advance (d :: ds) w).length ≤ (d :: ds).length :=
  Decidable.byCases (p := admits d w = true)
    (fun h =>
      let eq : advance (d :: ds) w = ds := ite_eq_left h
      Nat.le_trans (Nat.le_of_eq (congrArg List.length eq)) (Nat.le_succ _))
    (fun h => Nat.le_of_eq (congrArg List.length
      (show advance (d :: ds) w = d :: ds from ite_eq_right h)))

/-- Pointwise domination. Even a request sequence selected using earlier
words cannot run out when the maximum all-nonzero request succeeds. -/
theorem dominates : ∀ (ws : List Word) (ds : List Draw) (n : Nat), ds.length ≤ n →
    refused ds ws = true → refused (List.replicate n .nonzero) ws = true
  | ws, [], _n, _len, bad => False.elim (Bool.false_ne_true ((done ws).symm.trans bad))
  | _ws, _d :: _ds, 0, len, (_bad : _) => False.elim (Nat.not_succ_le_zero _ len)
  | [], _d :: _ds, _n + 1, _len, (_bad : _) => rfl
  | w :: ws, d :: ds, n + 1, len, bad =>
    let rest := List.replicate n Draw.nonzero
    let goal := fun req => refused req ws = true
    Decidable.byCases (p := admits .nonzero w = true)
      (fun take =>
        let a : advance (d :: ds) w = ds := ite_eq_left (acceptsNonzero w take d)
        let b : advance (.nonzero :: rest) w = rest := ite_eq_left take
        Eq.mpr (congrArg goal b) (dominates ws ds n (Nat.le_of_succ_le_succ len)
          (Eq.mp (congrArg goal a) bad)))
      (fun skip =>
        let b : advance (.nonzero :: rest) w = .nonzero :: rest := ite_eq_right skip
        Eq.mpr (congrArg goal b) (dominates ws (advance (d :: ds) w) (n + 1)
          (Nat.le_trans (fewer d ds w) len) bad))

private theorem succTest (a b : Nat) :
    decide (a < b) = decide (a + 1 < b + 1) :=
  Decidable.byCases (p := a < b)
    (fun h => (decide_eq_true h).trans (decide_eq_true (Nat.succ_lt_succ h)).symm)
    (fun h => (decide_eq_false h).trans
      (decide_eq_false (fun lt => h (Nat.lt_of_succ_lt_succ lt))).symm)

/-- The indicator used by the opened-point test is exactly the failure
to obtain the required number of field coordinates. -/
theorem fieldShort : ∀ (ws : List Word) (n : Nat),
    refused (List.replicate n .field) ws = decide ((fields ws).length < n)
  | ws, 0 => (done ws).trans (decide_eq_false (Nat.not_lt_zero _)).symm
  | [], n + 1 => (decide_eq_true (Nat.zero_lt_succ n)).symm
  | w :: ws, n + 1 =>
    let ds := List.replicate n Draw.field
    let test := fun xs : List Field => decide (xs.length < n + 1)
    Decidable.byCases (p := w.val < modulus)
      (fun h =>
        let take : advance (.field :: ds) w = ds :=
          ite_eq_left (decide_eq_true ⟨Nat.zero_le _, h⟩)
        let ok : asField w = some ⟨w.val, h⟩ := dite_eq_left h
        let append := List.filterMap_cons_some (l := ws) ok
        (congrArg (fun req => refused req ws) take).trans
          ((fieldShort ws n).trans ((succTest (fields ws).length n).trans
            (congrArg test append.symm))))
      (fun h =>
        let skip : advance (.field :: ds) w = .field :: ds :=
          ite_eq_right fun yes => h (of_decide_eq_true yes).2
        let bad : asField w = none := dite_eq_right h
        let drop := List.filterMap_cons_none (l := ws) bad
        (congrArg (fun req => refused req ws) skip).trans
          ((fieldShort ws (n + 1)).trans (congrArg test drop.symm)))

end PetitionPrivacy.PTZ4.Sampling
