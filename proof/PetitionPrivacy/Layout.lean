import PetitionPrivacy.Reindex

namespace PetitionPrivacy

theorem Reindex.injective {A B : Type} (e : Reindex A B) {x y : A}
    (eq : e.forward x = e.forward y) : x = y :=
  (e.left x).symm.trans ((congrArg e.backward eq).trans (e.left y))

namespace PTZ4.Domain

/-- Row-major blocks. The low digit is the index within a block. -/
def layout (rows width : Nat) [NeZero width] :
    Reindex (Fin rows × Fin width) (Fin (rows * width)) where
  forward p := ⟨p.2.val + width * p.1.val, calc
    p.2.val + width * p.1.val < width + width * p.1.val := Nat.add_lt_add_right p.2.isLt _
    _ = width * (p.1.val + 1) := (Nat.add_comm ..).trans (Nat.mul_succ ..).symm
    _ ≤ width * rows := Nat.mul_le_mul_left width p.1.isLt
    _ = rows * width := Nat.mul_comm ..⟩
  backward i :=
    let pos := Nat.pos_of_ne_zero (NeZero.ne width)
    (⟨i.val / width, (Nat.div_lt_iff_lt_mul pos).mpr i.isLt⟩,
     ⟨i.val % width, Nat.mod_lt _ pos⟩)
  left p := Prod.ext
    (Fin.ext ((Nat.add_mul_div_left p.2.val p.1.val p.2.pos).trans
      ((congrArg (· + p.1.val) (Nat.div_eq_of_lt p.2.isLt)).trans (Nat.zero_add _))))
    (Fin.ext ((Nat.add_mul_mod_self_left ..).trans (Nat.mod_eq_of_lt p.2.isLt)))
  right i := Fin.ext (Nat.mod_add_div i.val width)

variable {a b : Nat} {T : Type}

def append (u : Fin a → T) (v : Fin b → T) : Fin (a + b) → T :=
  Fin.addCases (motive := fun _ => T) u v

theorem onLeft (u : Fin a → T) (v : Fin b → T) (i : Fin a) :
    append u v (i.castAdd b) = u i :=
  Fin.addCases_left (motive := fun _ => T) (left := u) (right := v) i

theorem onRight (u : Fin a → T) (v : Fin b → T) (i : Fin b) :
    append u v (i.natAdd a) = v i :=
  Fin.addCases_right (motive := fun _ => T) (left := u) (right := v) i

theorem distinct {u : Fin a → T} {v : Fin b → T}
    (l : ∀ i j, u i = u j → i = j) (r : ∀ i j, v i = v j → i = j)
    (apart : ∀ i j, u i ≠ v j) :
    ∀ i j, append u v i = append u v j → i = j :=
  let left := onLeft u v
  let right := onRight u v
  let cross := fun (i : Fin a) (j : Fin b) (h : append u v (i.castAdd b) = append u v (j.natAdd a)) =>
    apart i j ((left i).symm.trans (h.trans (right j)))
  Fin.addCases
    (fun i => Fin.addCases
      (fun j eq => congrArg (Fin.castAdd b) (l i j ((left i).symm.trans (eq.trans (left j)))))
      (fun j eq => False.elim (cross i j eq)))
    (fun i => Fin.addCases
      (fun j eq => False.elim (cross j i eq.symm))
      (fun j eq => congrArg (Fin.natAdd a) (r i j ((right i).symm.trans (eq.trans (right j))))))

end PTZ4.Domain
end PetitionPrivacy
