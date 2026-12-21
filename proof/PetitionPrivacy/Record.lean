import PetitionPrivacy.Generator
import PetitionPrivacy.Layout
import PetitionPrivacy.Words

namespace PetitionPrivacy.PTZ4

def width (m : Mode) := m.columns + (lanes + lanes)
abbrev Key (m : Mode) := Fin (width m + (checks - 1)) → Field

variable {m : Mode}

/-- Wire order is witness, all R coordinates, then all S coordinates. -/
def flatten (v : VectorAt m) : Fin (width m) → Field :=
  Domain.append v.1 (Domain.append (fun l => (v.2 l).1) (fun l => (v.2 l).2))

def tag (h : Key m) (v : VectorAt m) : Tag :=
  fun j => (List.finRange (width m)).foldl (fun sum i =>
    let ij : Fin (width m + (checks - 1)) :=
      ⟨i.val + j.val, Nat.add_lt_add_of_lt_of_le i.isLt (Nat.le_of_lt_succ j.isLt)⟩
    sum + h ij * flatten v i) 0

def pointWords := 2688 / 4

def projectWords (z : PointString) : List Sampling.Word :=
  (List.range pointWords).map fun i =>
    let word := z.toNat >>> (32 * (pointWords - 1 - i) + 1)
    ⟨word % 2 ^ 31, Nat.mod_lt _ (of_decide_eq_true rfl)⟩

def sampled (z : PointString) := Sampling.fields (projectWords z)

theorem projectedLength (z : PointString) : (projectWords z).length = pointWords :=
  (List.length_map _).trans List.length_range

def pad (m : Mode) (z : PointString) : Option (Record m) :=
  let xs := sampled z
  if h : width m + checks ≤ xs.length then
    let get := fun i : Fin (width m + checks) =>
      xs.get ⟨i.val, Nat.lt_of_lt_of_le i.isLt h⟩
    let entry := fun i : Fin (width m) => get (i.castAdd checks)
    let cols := fun c : Column m => entry (c.castAdd (lanes + lanes))
    let rs := fun i : Fin (lanes + lanes) => entry (i.natAdd m.columns)
    let masks := fun l : Lane => (rs (l.castAdd lanes), rs (l.natAdd lanes))
    some ((cols, masks), fun j => get (j.natAdd (width m)))
  else none

/-- Both halves of a hidden record are independently padded. -/
def recordShift (h : Key m) (v : VectorAt m) : Permutation (Record m) :=
  let columns := Reindex.each fun i => Field.shift (v.1 i)
  let masks := Reindex.each fun l =>
    (Field.shift (v.2 l).1).pair (Field.shift (v.2 l).2)
  (columns.pair masks).pair (Reindex.each fun j => Field.shift (tag h v j))

def commitPoint (h : Key m) (v : VectorAt m) (r : Seed) : Option (Record m) :=
  (pad m (Generator.point r)).map (recordShift h v).forward

end PetitionPrivacy.PTZ4
