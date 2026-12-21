import PetitionPrivacy.Profile

/-!
An information-theoretic lookup for Petition's public table. Index 0
corresponds to bit 0 of the query. The same query selects every bit
of the payload. One-bit predicates and full padded outputs use the
same proof.
-/

namespace PetitionPrivacy.Sharing

abbrev Row := Fin 32
abbrev Query := BitVec 32
abbrev Table (width : Nat) := Row → BitVec width

variable {w : Nat}

def select (i : Row) : Query := BitVec.twoPow 32 i.val

def includeIf (b : Bool) (x : BitVec w) : BitVec w :=
  if b then x else 0#w

def part (table : Table w) (q : Query) (j : Row) : BitVec w :=
  includeIf q[j.val] (table j)

def subtotal (table : Table w) (q : Query) : List Row → BitVec w
  | [] => 0#w
  | j :: js => part table q j ^^^ subtotal table q js

def answer (table : Table w) (q : Query) : BitVec w :=
  subtotal table q (List.finRange 32)

private theorem distribute (x : BitVec w) : ∀ a b,
    includeIf (a ^^ b) x = includeIf a x ^^^ includeIf b x
  | false, false => (BitVec.xor_self (x := 0#w)).symm
  | false, true => BitVec.zero_xor.symm
  | true, false => BitVec.xor_zero.symm
  | true, true => BitVec.xor_self.symm

private theorem swap (a b c : BitVec w) : a ^^^ (b ^^^ c) = b ^^^ (a ^^^ c) :=
  (BitVec.xor_assoc a b c).symm.trans
    ((congrArg (· ^^^ c) (BitVec.xor_comm a b)).trans (BitVec.xor_assoc b a c))

private theorem merge (a b x y : BitVec w) :
    (a ^^^ b) ^^^ (x ^^^ y) = (a ^^^ x) ^^^ (b ^^^ y) :=
  (BitVec.xor_assoc ..).trans
    ((congrArg (a ^^^ ·) (swap b x y)).trans (BitVec.xor_assoc ..).symm)

private theorem linear (t : Table w) (q r : Query) : ∀ js,
    subtotal t (q ^^^ r) js = subtotal t q js ^^^ subtotal t r js
  | [] => (BitVec.xor_self (x := 0#w)).symm
  | j :: js =>
    let step : part t (q ^^^ r) j = part t q j ^^^ part t r j :=
      (congrArg (fun b => includeIf b (t j)) (BitVec.getElem_xor j.isLt)).trans
        (distribute (t j) q[j.val] r[j.val])
    (congr (congrArg (fun x y : BitVec w => x ^^^ y) step) (linear t q r js)).trans (merge ..)

theorem addQueries (table : Table w) (q r : Query) :
    answer table (q ^^^ r) = answer table q ^^^ answer table r :=
  linear table q r (List.finRange 32)

private theorem miss (t : Table w) {i j : Row} (ne : j ≠ i) :
    part t (select i) j = 0#w :=
  let h : j.val ≠ i.val := fun eq => ne (Fin.ext eq)
  let zero : (select i)[j.val] = false :=
    (BitVec.getElem_twoPow (i := i.val) j.isLt).trans (decide_eq_false h)
  congrArg (fun b => includeIf b (t j)) zero

private theorem hit (t : Table w) (i : Row) : part t (select i) i = t i :=
  let one : (select i)[i.val] = true :=
    (BitVec.getElem_twoPow (i := i.val) i.isLt).trans (decide_eq_true rfl)
  congrArg (fun b => includeIf b (t i)) one

private theorem without (t : Table w) (i : Row) : ∀ js, i ∉ js →
    subtotal t (select i) js = 0#w
  | [], _absent => rfl
  | j :: js, h =>
    let zero := miss t (i := i) (j := j)
      (fun eq => h (List.mem_cons.mpr (.inl eq.symm)))
    let rest := without t i js (fun mem => h (List.mem_cons.mpr (.inr mem)))
    (congrArg (· ^^^ subtotal t (select i) js) zero).trans (BitVec.zero_xor.trans rest)

private theorem once (t : Table w) (i : Row) : ∀ js : List Row, js.Nodup → i ∈ js →
    subtotal t (select i) js = t i
  | [], _nd, h => False.elim (List.not_mem_nil h)
  | j :: js, nd, h =>
    let tail := List.nodup_cons.mp nd
    (List.mem_cons.mp h).elim
      (fun eq =>
        let zero := without t i js (fun mem => tail.1 (eq ▸ mem))
        let selected : part t (select i) j = t i :=
          (congrArg (part t (select i)) eq.symm).trans (hit t i)
        (congrArg (part t (select i) j ^^^ ·) zero).trans (BitVec.xor_zero.trans selected))
      (fun mem =>
        let zero := miss t (i := i) (j := j) (fun eq => tail.1 (eq.symm ▸ mem))
        (congrArg (· ^^^ subtotal t (select i) js) zero).trans
          (BitVec.zero_xor.trans (once t i js tail.2 mem)))

theorem oneHot (t : Table w) (i : Row) : answer t (select i) = t i :=
  once t i (List.finRange 32) (List.nodup_finRange 32) (List.mem_finRange i)

def replies (t : Table w) (i : Row) (q : Query) : BitVec w × BitVec w :=
  (answer t q, answer t (select i ^^^ q))

def reconstruct (a : BitVec w × BitVec w) := a.1 ^^^ a.2

theorem recovery (t : Table w) (i : Row) (q : Query) :
    reconstruct (replies t i q) = t i :=
  let eq := (addQueries t (select i) q).trans
    (BitVec.xor_comm (answer t (select i)) (answer t q))
  (congrArg (answer t q ^^^ ·) eq).trans
    ((xorTwice (answer t q) (answer t (select i))).trans (oneHot t i))

end PetitionPrivacy.Sharing
