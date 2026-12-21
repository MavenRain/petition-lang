import PetitionPrivacy.Polynomial

namespace PetitionPrivacy.PTZ4.Coeff

private def roll (x : Field) (n : Nat) : Permutation (Field × Field × Coeff n) where
  forward v := (v.1 + x * v.2.1, v.2)
  backward v := ((Field.shift (x * v.2.1)).backward v.1, v.2)
  left v :=
    let t := Field.shift (x * v.2.1)
    Prod.ext ((congrArg t.backward (Field.comm v.1 (x * v.2.1))).trans (t.left v.1)) rfl
  right v :=
    let t := Field.shift (x * v.2.1)
    Prod.ext ((Field.comm ..).trans (t.right v.1)) rfl

/-- Split off the remainder at x and the coefficients of the quotient by
(X - x). This change of variables needs no division in the base field. -/
def divide (x : Field) : (n : Nat) → Reindex (Coeff (n + 1)) (Field × Coeff n)
  | 0 => split 0
  | n + 1 =>
    (split (n + 1)).thenDo
      (((Reindex.identity Field).pair (divide x n)).thenDo
        ((roll x n).thenDo ((Reindex.identity Field).pair (split n).reverse)))

theorem division (x y : Field) : ∀ (n : Nat) (f : Coeff (n + 1)),
    ((divide x n).forward f).1 +
      (-x + y) * eval y ((divide x n).forward f).2 = eval y f
  | 0, f => congrArg (f 0 + ·) ((Fin.mul_zero _).trans (Fin.mul_zero _).symm)
  | n + 1, f =>
    let r := (divide x n).forward (tail f)
    (Field.hornerStep (f 0) r.1 (eval y r.2) x y).trans
      (congrArg (fun v => f 0 + y * v) (division x y n (tail f)))

theorem remainder (x : Field) (n : Nat) (f : Coeff (n + 1)) :
    ((divide x n).forward f).1 = eval x f :=
  let r := (divide x n).forward f
  let zero : (-x + x) * eval x r.2 = 0 :=
    (congrArg (· * eval x r.2) (Field.cancel x)).trans (Fin.zero_mul _)
  (Fin.add_zero r.1).symm.trans
    ((congrArg (r.1 + ·) zero.symm).trans (division x x n f))

end PetitionPrivacy.PTZ4.Coeff
