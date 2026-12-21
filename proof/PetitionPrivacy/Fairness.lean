import PetitionPrivacy.Words

/-!
Successful ordinary draws are unbiased. Give each input tape for one
target pad a unique partner for any other target of the same width.
Keep rejections and the entire unused suffix in place.
-/

namespace PetitionPrivacy.PTZ4.Sampling

private def encode (x : Field) : Word :=
  ⟨x.val, Nat.lt_of_lt_of_le x.isLt (of_decide_eq_true rfl)⟩

private def fill : List Field → List Word → List Word
  | [], ws => ws
  | _x :: _xs, [] => []
  | x :: xs, w :: ws =>
    if w.val < modulus then encode x :: fill xs ws else w :: fill (x :: xs) ws

private theorem hit (x : Field) (xs : List Field) {w : Word} (ws : List Word)
    (h : w.val < modulus) : fill (x :: xs) (w :: ws) = encode x :: fill xs ws :=
  ite_eq_left h

private theorem miss (x : Field) (xs : List Field) {w : Word} (ws : List Word)
    (h : ¬w.val < modulus) : fill (x :: xs) (w :: ws) = w :: fill (x :: xs) ws :=
  ite_eq_right h

private theorem readHit {w : Word} (ws : List Word) (n : Nat) (h : w.val < modulus) :
    (fields (w :: ws)).take (n + 1) = ⟨w.val, h⟩ :: (fields ws).take n :=
  let eq : asField w = some ⟨w.val, h⟩ := dite_eq_left h
  congrArg (List.take (n + 1)) (List.filterMap_cons_some (l := ws) eq)

private theorem readMiss {w : Word} (ws : List Word) (h : ¬w.val < modulus) :
    fields (w :: ws) = fields ws :=
  List.filterMap_cons_none (f := asField) (dite_eq_right h)

private structure Refilled (xs ys : List Field) (ws out : List Word) : Prop where
  length : out.length = ws.length
  read : (fields out).take ys.length = ys
  undo : fill xs out = ws

private theorem refill : ∀ (ws : List Word) (xs ys : List Field),
    xs.length = ys.length → (fields ws).take xs.length = xs →
    Refilled xs ys ws (fill ys ws)
  | [], [], [], _len, (_ok : _) => ⟨rfl, rfl, rfl⟩
  | _w :: _ws, [], [], _len, (_ok : _) => ⟨rfl, rfl, rfl⟩
  | _ws, [], _y :: _ys, len, (_ok : _) => False.elim (Nat.succ_ne_zero _ len.symm)
  | _ws, _x :: _xs, [], len, (_ok : _) => False.elim (Nat.succ_ne_zero _ len)
  | [], x :: xs, _y :: _ys, _len, ok => False.elim (List.cons_ne_nil x xs ok.symm)
  | w :: ws, x :: xs, y :: ys, len, ok =>
    Decidable.byCases (p := w.val < modulus)
      (fun h =>
        let eq := List.cons.inj ((readHit ws xs.length h).symm.trans ok)
        let ih := refill ws xs ys (Nat.succ.inj len) eq.2
        let original : encode x = w := (congrArg encode eq.1.symm)
        Eq.mpr (congrArg (Refilled (x :: xs) (y :: ys) (w :: ws)) (hit y ys ws h))
          ⟨congrArg Nat.succ ih.length,
           (readHit (w := encode y) _ ys.length y.isLt).trans (congrArg (y :: ·) ih.read),
           (hit x xs (w := encode y) _ y.isLt).trans
             (congr (congrArg List.cons original) ih.undo)⟩)
      (fun h =>
        let rest := (congrArg (List.take (x :: xs).length) (readMiss ws h).symm).trans ok
        let ih := refill ws (x :: xs) (y :: ys) len rest
        Eq.mpr (congrArg (Refilled (x :: xs) (y :: ys) (w :: ws)) (miss y ys ws h))
          ⟨congrArg Nat.succ ih.length,
           (congrArg (List.take (y :: ys).length) (readMiss _ h)).trans ih.read,
           (miss x xs _ h).trans (congrArg (w :: ·) ih.undo)⟩)

/-- The sampler stops after the last requested coordinate. -/
abbrev Produces (n : Nat) (xs : List Field) :=
  {ws : List Word // ws.length = n ∧ (fields ws).take xs.length = xs}

private def send {n : Nat} {xs ys : List Field} (same : xs.length = ys.length)
    (t : Produces n xs) : Produces n ys :=
  let h := refill t.val xs ys same t.property.2
  ⟨fill ys t.val, h.length.trans t.property.1, h.read⟩

def unbiased (n : Nat) (xs ys : List Field) (same : xs.length = ys.length) :
    Reindex (Produces n xs) (Produces n ys) where
  forward := send same
  backward := send same.symm
  left t := Subtype.ext (refill t.val xs ys same t.property.2).undo
  right t := Subtype.ext (refill t.val ys xs same.symm t.property.2).undo

end PetitionPrivacy.PTZ4.Sampling
