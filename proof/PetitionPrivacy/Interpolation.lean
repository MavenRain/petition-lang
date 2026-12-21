import PetitionPrivacy.Division

namespace PetitionPrivacy.PTZ4

/-- Only distinct nodes with invertible differences are needed.
Inverse data is public, independent of any trace. -/
structure Nodes (n : Nat) where
  point : Fin n → Field
  inverse : ∀ i j : Fin n, i ≠ j → Field
  law : ∀ i j h, inverse i j h * (-point i + point j) = 1

namespace Nodes

variable {n : Nat}

private theorem apart {i j : Fin n} (h : i ≠ j) : i.succ ≠ j.succ :=
  fun eq => h (Fin.ext (Nat.succ.inj (congrArg Fin.val eq)))

def tail (g : Nodes (n + 1)) : Nodes n where
  point i := g.point i.succ
  inverse i j h := g.inverse i.succ j.succ (apart h)
  law i j h := g.law i.succ j.succ (apart h)

def gap (g : Nodes (n + 1)) (j : Fin n) : Scale :=
  let h : (0 : Fin (n + 1)) ≠ j.succ :=
    fun eq => Nat.succ_ne_zero j.val (congrArg Fin.val eq.symm)
  ⟨-g.point 0 + g.point j.succ, g.inverse 0 j.succ h, g.law 0 j.succ h⟩

/-- Send coefficients to values. In the inverse direction first recover
the quotient evaluations (subtract the first value and divide by the
corresponding gap). Interpolate the quotient on the remaining nodes. -/
def coordinates : {n : Nat} → Nodes n → Permutation (Coeff n)
  | 0, _g => Reindex.identity (Coeff 0)
  | n + 1, g =>
    let rest := (Reindex.identity Field).triangular fun a =>
      (coordinates g.tail).thenDo
        (Reindex.each fun i => (g.gap i).times.thenDo (Field.shift a))
    (Coeff.divide (g.point 0) n).thenDo (rest.thenDo (Coeff.split n).reverse)

theorem evaluates : ∀ {n} (g : Nodes n) (f : Coeff n) (i : Fin n),
    g.coordinates.forward f i = Coeff.eval (g.point i) f
  | 0, _g, _f, i => Fin.elim0 i
  | n + 1, g, f, i =>
    let x := g.point 0
    let r := (Coeff.divide x n).forward f
    Fin.cases (motive := fun j => g.coordinates.forward f j = Coeff.eval (g.point j) f)
      (Coeff.remainder x n f)
      (fun j =>
        (congrArg (fun v => r.1 + (-x + g.point j.succ) * v)
          (evaluates g.tail r.2 j)).trans (Coeff.division x (g.point j.succ) n f)) i

end Nodes
end PetitionPrivacy.PTZ4
