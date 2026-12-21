import PetitionPrivacy.Interpolation

namespace PetitionPrivacy.PTZ4

/-- Two evaluation grids with the same first a points. PTZ4 orders H
with 48 trace rounds of each bit first. The mixed grid keeps those
rows, then uses one evaluation from each group. -/
structure Grids (a b : Nat) where
  onTrace : Nodes (a + b)
  onMixed : Nodes (a + b)
  common : ∀ i : Fin a,
    onMixed.point (i.castAdd b) = onTrace.point (i.castAdd b)

namespace Grids

variable {a b : Nat} {C : Type}

abbrev Rows (n : Nat) (C : Type) := Fin n → C → Field

private def blocks (a b : Nat) (C : Type) :
    Reindex (C → Coeff (a + b)) (Rows a C × Rows b C) where
  forward f := (fun i c => f c (i.castAdd b), fun j c => f c (j.natAdd a))
  backward p c := Fin.addCases (motive := fun _ => Field) (fun i => p.1 i c) (fun j => p.2 j c)
  left f := funext fun c => funext fun i =>
    Fin.addCases (m := a) (n := b) (motive := fun j =>
      Fin.addCases (motive := fun _ => Field) (fun h => f c (h.castAdd b))
        (fun h => f c (h.natAdd a)) j = f c j)
      (fun h => Fin.addCases_left h) (fun h => Fin.addCases_right h) i
  right p := Prod.ext (funext fun i => funext fun c =>
    Fin.addCases_left (motive := fun _ => Field)
      (left := fun h => p.1 h c) (right := fun h => p.2 h c) i)
    (funext fun j => funext fun c =>
      Fin.addCases_right (motive := fun _ => Field)
        (left := fun h => p.1 h c) (right := fun h => p.2 h c) j)

private def coordinates (g : Nodes (a + b)) :
    Reindex (C → Coeff (a + b)) (Rows a C × Rows b C) :=
  (Reindex.each (fun (_c : C) => g.coordinates)).thenDo (blocks a b C)

def point (g : Grids a b) (q : Fin b) : Field :=
  g.onMixed.point (q.natAdd a)

private theorem fixed (g : Grids a b) (w : C → Coeff (a + b)) :
    ((coordinates g.onMixed).forward w).1 = ((coordinates g.onTrace).forward w).1 :=
  funext fun i => funext fun c =>
    (g.onMixed.evaluates (w c) (i.castAdd b)).trans
      ((congrArg (fun x => Coeff.eval x (w c)) (g.common i)).trans
        (g.onTrace.evaluates (w c) (i.castAdd b)).symm)

def openings (g : Grids a b) (t : Rows a C) : Permutation (Rows b C) :=
  let tr := coordinates (C := C) g.onTrace
  (tr.reverse.thenDo (coordinates g.onMixed)).fiber
    (fun u v => (g.fixed (tr.backward (u, v))).trans
      (congrArg Prod.fst (tr.right (u, v)))) t

def polynomial (g : Grids a b) (t : Rows a C) (f : Rows b C) : C → Coeff (a + b) :=
  (coordinates g.onTrace).backward (t, f)

theorem traceFixed (g : Grids a b) (t : Rows a C) (f : Rows b C) (i : Fin a) (c : C) :
    Coeff.eval (g.onTrace.point (i.castAdd b)) (g.polynomial t f c) = t i c :=
  (g.onTrace.evaluates (g.polynomial t f c) (i.castAdd b)).symm.trans
    (congrFun (congrFun (congrArg Prod.fst ((coordinates g.onTrace).right (t, f))) i) c)

theorem traceFree (g : Grids a b) (t : Rows a C) (f : Rows b C) (j : Fin b) (c : C) :
    Coeff.eval (g.onTrace.point (j.natAdd a)) (g.polynomial t f c) = f j c :=
  (g.onTrace.evaluates (g.polynomial t f c) (j.natAdd a)).symm.trans
    (congrFun (congrFun (congrArg Prod.snd ((coordinates g.onTrace).right (t, f))) j) c)

theorem openedValue (g : Grids a b) (t : Rows a C) (f : Rows b C) (q : Fin b) (c : C) :
    (g.openings t).forward f q c = Coeff.eval (g.point q) (g.polynomial t f c) :=
  g.onMixed.evaluates (g.polynomial t f c) (q.natAdd a)

/-- Keep kernel conversion from unfolding 4096 recursive divisions in
the session proof. Export the checked map and its evaluation equation. -/
opaque chart (g : Grids a b) (t : Rows a C) :
    {e : Permutation (Rows b C) // ∀ f q c,
      e.forward f q c = Coeff.eval (g.point q) (g.polynomial t f c)} :=
  ⟨g.openings t, g.openedValue t⟩

end Grids

abbrev Geometry := Grids fixedRows freeRows

def Grids.atQuery (g : Geometry) (q : Query) (r : Responses) : Local :=
  fun l => (Coeff.eval (g.point q) (r l).1, Coeff.evalZeroSum (g.point q) (r l).2)

end PetitionPrivacy.PTZ4
