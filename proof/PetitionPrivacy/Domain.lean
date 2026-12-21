import PetitionPrivacy.Gaps
import PetitionPrivacy.Layout
import PetitionPrivacy.Geometry

namespace PetitionPrivacy.PTZ4.Domain

abbrev Bytes := Query → Fin 256

private def row {n : Nat} [NeZero n] (column : Fin n → Fin 64)
    (i : Fin (64 * n)) : Fin k :=
  let p := (layout 64 n).backward i
  (layout 64 64).forward (p.1, column p.2)

private theorem rowsDistinct {n : Nat} [NeZero n] (column : Fin n → Fin 64)
    (inj : ∀ i j, column i = column j → i = j) :
    ∀ i j, row column i = row column j → i = j :=
  fun i j h =>
    let eq := (layout 64 64).injective h
    (layout 64 n).reverse.injective (x := i) (y := j)
      (Prod.ext (congrArg (fun p : Fin 64 × Fin 64 => p.1) eq)
        (inj _ _ (congrArg (fun p : Fin 64 × Fin 64 => p.2) eq)))

def fixed : Fin fixedRows → Fin k := row (n := 48) (Fin.castAdd 16)
def free : Fin freeRows → Fin k := row (Fin.natAdd 48 (m := 16))

theorem traceDistinct : ∀ i j, append fixed free i = append fixed free j → i = j :=
  let fixedInj := rowsDistinct (Fin.castAdd 16 (n := 48))
    (fun _i _j h => Fin.ext (congrArg (fun x : Fin 64 => x.val) h))
  let freeInj := rowsDistinct (Fin.natAdd 48 (m := 16))
    (fun _i _j h => Fin.ext (Nat.add_left_cancel (congrArg Fin.val h)))
  distinct fixedInj freeInj (fun i j h =>
    let t := ((layout 64 48).backward i).2
    let s := ((layout 64 16).backward j).2
    let eq : t.val = 48 + s.val :=
      congrArg (fun p : Fin 64 × Fin 64 => p.2.val) ((layout 64 64).injective h)
    Nat.not_le_of_lt t.isLt (Nat.le_trans (Nat.le_add_right 48 s.val) (Nat.le_of_eq eq.symm)))

/-- H uses powers 16*t. The full evaluation coset uses 2*j+1. -/
def traceIndex (i : Fin k) : Exponent :=
  (layout points 2).forward ((layout k 8).forward (i, 0), 0)

def requested (bytes : Bytes) (q : Query) : Fin points :=
  (layout queries 32).forward
    (q, ⟨(bytes q).val % 32, Nat.mod_lt _ (of_decide_eq_true rfl)⟩)

def evaluationIndex (i : Fin points) : Exponent :=
  (layout points 2).forward (i, 1)

theorem traceIndexDistinct (i j : Fin k) (h : traceIndex i = traceIndex j) : i = j :=
  congrArg Prod.fst ((layout k 8).injective
    (congrArg Prod.fst ((layout points 2).injective h)))

theorem evaluationDistinct (i j : Fin points)
    (h : evaluationIndex i = evaluationIndex j) : i = j :=
  congrArg Prod.fst ((layout points 2).injective h)

theorem requestDistinct (bytes : Bytes) (i j : Query)
    (h : requested bytes i = requested bytes j) : i = j :=
  congrArg Prod.fst ((layout queries 32).injective h)

theorem disjoint (i : Fin k) (j : Fin points) : traceIndex i ≠ evaluationIndex j :=
  fun h =>
    let eq : (0 : Fin 2) = 1 := congrArg Prod.snd ((layout points 2).injective h)
    (of_decide_eq_true rfl : (0 : Fin 2) ≠ 1) eq

def traceOrder := append (traceIndex ∘ fixed) (traceIndex ∘ free)

def mixedOrder (bytes : Bytes) :=
  append (traceIndex ∘ fixed) (evaluationIndex ∘ requested bytes)

private theorem fixedDistinct (i j : Fin fixedRows) (h : fixed i = fixed j) : i = j :=
  let eq := (onLeft fixed free i).trans (h.trans (onLeft fixed free j).symm)
  Fin.ext (congrArg (fun x : Fin k => x.val) (traceDistinct _ _ eq))

private theorem freeDistinct (i j : Fin freeRows) (h : free i = free j) : i = j :=
  let eq := (onRight fixed free i).trans (h.trans (onRight fixed free j).symm)
  Fin.ext (Nat.add_left_cancel (congrArg Fin.val (traceDistinct _ _ eq)))

theorem traceOrderDistinct : ∀ i j, traceOrder i = traceOrder j → i = j :=
  distinct (fun i j h => fixedDistinct i j (traceIndexDistinct _ _ h))
    (fun i j h => freeDistinct i j (traceIndexDistinct _ _ h))
    (fun i j h =>
      let eq := (onLeft fixed free i).trans
        ((traceIndexDistinct _ _ h).trans (onRight fixed free j).symm)
      let falseEq : i.val = fixedRows + j.val := congrArg Fin.val (traceDistinct _ _ eq)
      Nat.not_le_of_lt i.isLt
        (Nat.le_trans (Nat.le_add_right _ _) (Nat.le_of_eq falseEq.symm)))

theorem mixedOrderDistinct (bytes : Bytes) :
    ∀ i j, mixedOrder bytes i = mixedOrder bytes j → i = j :=
  distinct (fun i j h => fixedDistinct i j (traceIndexDistinct _ _ h))
    (fun i j h => requestDistinct bytes i j (evaluationDistinct _ _ h))
    (fun i j => disjoint (fixed i) (requested bytes j))

def grid (bytes : Bytes) : Geometry where
  onTrace := nodes traceOrder traceOrderDistinct
  onMixed := nodes (mixedOrder bytes) (mixedOrderDistinct bytes)
  common i :=
    let eq := (onLeft (traceIndex ∘ fixed) (evaluationIndex ∘ requested bytes) i).trans
      (onLeft (traceIndex ∘ fixed) (traceIndex ∘ free) i).symm
    congrArg (fun j : Exponent => power root j.val) eq

theorem atRequest (bytes : Bytes) (q : Query) :
    (grid bytes).point q = power root (evaluationIndex (requested bytes q)).val :=
  congrArg (fun j : Exponent => power root j.val)
    (onRight (traceIndex ∘ fixed) (evaluationIndex ∘ requested bytes) q)

theorem atFixed (bytes : Bytes) (i : Fin fixedRows) :
    (grid bytes).onTrace.point (i.castAdd freeRows) = power root (traceIndex (fixed i)).val :=
  congrArg (fun j : Exponent => power root j.val)
    (onLeft (traceIndex ∘ fixed) (traceIndex ∘ free) i)

theorem atFree (bytes : Bytes) (j : Fin freeRows) :
    (grid bytes).onTrace.point (j.natAdd fixedRows) = power root (traceIndex (free j)).val :=
  congrArg (fun j : Exponent => power root j.val)
    (onRight (traceIndex ∘ fixed) (traceIndex ∘ free) j)

end PetitionPrivacy.PTZ4.Domain
