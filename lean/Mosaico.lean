/-
  Un patrón de celdas menores que un píxel, pintado con su color medio: cuánto se aparta de la cuenta exacta.

  Las posiciones son enteras: una rejilla tan fina como se quiera. La celda mide `P` y el píxel ve `n` posiciones
  seguidas desde cualquier sitio. `f` dice cuánto hay en cada una, entre 0 y `V`.

  1. `fila_ok`    En una dimensión, la suma por `P` se aparta de `n` veces la de una celda en `P * P * V` como mucho:
                  repartido, `V * P / n`.
  2. `celda_ok`   En dos, con celda `P x Q` y píxel `n x m`: repartido, `V * (P / n + Q / m)`.

  Es decir: el error es como mucho lo que mide la celda, en píxeles, a lo ancho más a lo alto. Con una celda de una
  décima de píxel, un quinto del contraste; a un píxel la cota ya no dice nada, y ahí manda la prueba, no el teorema.
  Supone una celda que se repite sin pisarse. Lean 4.35.0, sin Mathlib.
-/
namespace Mosaico

/-- La suma de `n` valores seguidos desde `a`. -/
def suma (f : Nat → Nat) (a : Nat) : Nat → Nat
  | 0 => 0
  | n + 1 => suma f a n + f (a + n)

theorem suma_mas (f : Nat → Nat) (a n m : Nat) : suma f a (n + m) = suma f a n + suma f (a + n) m := by
  induction m with
  | zero => simp [suma]
  | succ m ih => rw [← Nat.add_assoc, suma, ih, suma, Nat.add_assoc, Nat.add_assoc]

theorem suma_tope (f : Nat → Nat) (V a n : Nat) (hf : ∀ i, f i ≤ V) : suma f a n ≤ n * V := by
  induction n with
  | zero => simp [suma]
  | succ n ih => rw [suma, Nat.succ_mul]; exact Nat.add_le_add ih (hf _)

/-- Un periodo suma lo mismo empiece donde empiece. -/
theorem suma_periodo (f : Nat → Nat) (P a : Nat) (hp : ∀ i, f (i + P) = f i) : suma f a P = suma f 0 P := by
  induction a with
  | zero => rfl
  | succ a ih =>
    have h1 := suma_mas f a 1 P
    have h2 := suma_mas f a P 1
    rw [Nat.add_comm 1 P, h2] at h1
    have h3 : suma f (a + P) 1 = suma f a 1 := by simp [suma, hp]
    omega

theorem suma_periodos (f : Nat → Nat) (P a q : Nat) (hp : ∀ i, f (i + P) = f i) : suma f a (P * q) = q * suma f 0 P := by
  induction q with
  | zero => simp [suma]
  | succ q ih => rw [Nat.mul_succ, suma_mas, ih, suma_periodo f P (a + P * q) hp, Nat.succ_mul]

/-- `n` posiciones cualesquiera contra la media de la celda, por los dos lados. -/
theorem fila_ok (f : Nat → Nat) (P V a n : Nat) (hP : 0 < P) (hp : ∀ i, f (i + P) = f i) (hf : ∀ i, f i ≤ V) :
    P * suma f a n ≤ n * suma f 0 P + P * P * V ∧ n * suma f 0 P ≤ P * suma f a n + P * P * V := by
  have hn : n = P * (n / P) + n % P := (Nat.div_add_mod n P).symm
  have hr : n % P < P := Nat.mod_lt _ hP
  generalize n / P = q at hn
  generalize n % P = r at hn hr
  subst hn
  rw [suma_mas, suma_periodos f P a q hp]
  have h1 := suma_tope f V (a + P * q) r hf
  have h2 := suma_tope f V 0 P hf
  generalize suma f (a + P * q) r = R at h1
  generalize suma f 0 P = S at h2
  have h3 : P * R ≤ P * P * V := by
    calc P * R ≤ P * (r * V) := Nat.mul_le_mul_left _ h1
      _ ≤ P * (P * V) := Nat.mul_le_mul_left _ (Nat.mul_le_mul_right _ (Nat.le_of_lt hr))
      _ = P * P * V := (Nat.mul_assoc _ _ _).symm
  have h4 : r * S ≤ P * P * V := by
    calc r * S ≤ P * (P * V) := Nat.mul_le_mul (Nat.le_of_lt hr) h2
      _ = P * P * V := (Nat.mul_assoc _ _ _).symm
  have e1 : P * (q * S + R) = P * q * S + P * R := by rw [Nat.mul_add, Nat.mul_assoc]
  have e2 : (P * q + r) * S = P * q * S + r * S := Nat.add_mul _ _ _
  rw [e1, e2]
  constructor <;> omega

theorem suma_le (f g : Nat → Nat) (a n : Nat) (h : ∀ i, f i ≤ g i) : suma f a n ≤ suma g a n := by
  induction n with
  | zero => simp [suma]
  | succ n ih => exact Nat.add_le_add ih (h _)

theorem suma_afin (f : Nat → Nat) (k c a n : Nat) : suma (fun i => k * f i + c) a n = k * suma f a n + n * c := by
  induction n with
  | zero => simp [suma]
  | succ n ih => simp only [suma]; rw [ih, Nat.mul_add, Nat.succ_mul]; omega

/-- El píxel de `n x m` en `(a, b)` contra la media de una celda de `P x Q`. -/
theorem celda_ok (f : Nat → Nat → Nat) (P Q V a b n m : Nat) (hP : 0 < P) (hQ : 0 < Q)
    (hx : ∀ y i, f y (i + P) = f y i) (hy : ∀ y i, f (y + Q) i = f y i) (hf : ∀ y i, f y i ≤ V) :
    let W := suma (fun y => suma (f y) a n) b m
    let T := suma (fun y => suma (f y) 0 P) 0 Q
    Q * (P * W) ≤ n * (m * T) + n * (Q * Q * (P * V)) + Q * (m * (P * P * V)) ∧
    n * (m * T) ≤ Q * (P * W) + n * (Q * Q * (P * V)) + Q * (m * (P * P * V)) := by
  intro W T
  let S : Nat → Nat := fun y => suma (f y) 0 P
  have hS : ∀ y, S (y + Q) = S y := fun y => by
    show suma (f (y + Q)) 0 P = suma (f y) 0 P
    rw [show f (y + Q) = f y from funext (hy y)]
  have hV : ∀ y, S y ≤ P * V := fun y => suma_tope (f y) V 0 P (hf y)
  have hc := fila_ok S Q (P * V) b m hQ hS hV
  have h1 : P * W ≤ n * suma S b m + m * (P * P * V) := by
    have h := suma_le (fun y => P * suma (f y) a n + 0) (fun y => n * S y + P * P * V) b m
      (fun y => (fila_ok (f y) P V a n hP (hx y) (hf y)).1)
    rw [suma_afin, suma_afin] at h; simpa using h
  have h2 : n * suma S b m ≤ P * W + m * (P * P * V) := by
    have h := suma_le (fun y => n * S y + 0) (fun y => P * suma (f y) a n + P * P * V) b m
      (fun y => (fila_ok (f y) P V a n hP (hx y) (hf y)).2)
    rw [suma_afin, suma_afin] at h; simpa using h
  have c1 := Nat.mul_le_mul_left n hc.1
  have c2 := Nat.mul_le_mul_left n hc.2
  have d1 := Nat.mul_le_mul_left Q h1
  have d2 := Nat.mul_le_mul_left Q h2
  have e : Q * (n * suma S b m) = n * (Q * suma S b m) := Nat.mul_left_comm _ _ _
  simp only [Nat.mul_add] at c1 c2 d1 d2
  have hT : suma S 0 Q = T := rfl
  rw [hT] at c1 c2
  rw [e] at d1 d2
  constructor <;> omega

end Mosaico

#print axioms Mosaico.fila_ok
#print axioms Mosaico.celda_ok
