/-
  Guiones mucho menores que un píxel: pintar el tono medio en vez de cada guion.

  `tono_ok`   En cualquier ventana [x, y) de la línea, la tinta de verdad y la del tono medio (T/P de la longitud) se separan como mucho
              2·T·(P − T)/P ≤ P/2. Con P < 0,05 px, menos de 0,025 px de línea por ventana.

  El patrón puede tener los guiones que quiera: solo se usa que en cada periodo hay `T` de tinta de `P`. Sobre enteros (coma fija). Lean 4.35.0, sin Mathlib.
-/
namespace Guion

/-- La tinta de los primeros `r` de un periodo: ni más que `r` ni que `T`, y el hueco tampoco pasa de `P − T`. -/
structure Patron where
  (P T : Int)
  tinta : Int → Int
  pos : 0 < P
  cabe : 0 ≤ T ∧ T ≤ P
  cota : ∀ r, 0 ≤ r → r < P → 0 ≤ tinta r ∧ tinta r ≤ r ∧ tinta r ≤ T ∧ r - tinta r ≤ P - T

/-- La tinta de `[0, x)`. -/
def Patron.hasta (p : Patron) (x : Int) : Int := x / p.P * p.T + p.tinta (x % p.P)

theorem fase_ok (p : Patron) (x : Int) :
    -(p.T * (p.P - p.T)) ≤ p.P * p.hasta x - p.T * x ∧ p.P * p.hasta x - p.T * x ≤ p.T * (p.P - p.T) := by
  have hr0 := Int.emod_nonneg x (Int.ne_of_gt p.pos)
  have hr1 := Int.emod_lt_of_pos x p.pos
  obtain ⟨h0, h1, h2, h3⟩ := p.cota _ hr0 hr1
  obtain ⟨c0, c1⟩ := p.cabe
  have hx := Int.mul_ediv_add_emod x p.P
  unfold Patron.hasta
  generalize x / p.P = q at *; generalize x % p.P = r at *; generalize p.tinta r = f at *
  have hP := p.pos
  generalize p.P = P at *; generalize p.T = T at *
  have e : P * (q * T + f) - T * x = P * f - T * r := by rw [← hx]; grind
  rw [e]
  -- P·f − T·r = (P − T)·f − T·(r − f), con 0 ≤ f ≤ T y 0 ≤ r − f ≤ P − T
  have e2 : P * f - T * r = (P - T) * f - T * (r - f) := by grind
  rw [e2]
  have a1 : 0 ≤ (P - T) * f := Int.mul_nonneg (by omega) h0
  have a2 : (P - T) * f ≤ (P - T) * T := Int.mul_le_mul_of_nonneg_left h2 (by omega)
  have b1 : 0 ≤ T * (r - f) := Int.mul_nonneg c0 (by omega)
  have b2 : T * (r - f) ≤ T * (P - T) := Int.mul_le_mul_of_nonneg_left h3 c0
  have k : (P - T) * T = T * (P - T) := Int.mul_comm _ _
  omega

/-- `P` veces el error de una ventana, y su cota sin `T`. -/
theorem tono_ok (p : Patron) (x y : Int) :
    -(2 * (p.T * (p.P - p.T))) ≤ p.P * (p.hasta y - p.hasta x) - p.T * (y - x) ∧
    p.P * (p.hasta y - p.hasta x) - p.T * (y - x) ≤ 2 * (p.T * (p.P - p.T)) ∧
    4 * (p.T * (p.P - p.T)) ≤ p.P * p.P := by
  have hx := fase_ok p x; have hy := fase_ok p y
  have e : p.P * (p.hasta y - p.hasta x) - p.T * (y - x) = (p.P * p.hasta y - p.T * y) - (p.P * p.hasta x - p.T * x) := by grind
  have s : 0 ≤ (p.P - 2 * p.T) * (p.P - 2 * p.T) := by
    rcases Int.le_total 0 (p.P - 2 * p.T) with h | h
    · exact Int.mul_nonneg h h
    · exact Int.mul_nonneg_of_nonpos_of_nonpos h h
  have s2 : (p.P - 2 * p.T) * (p.P - 2 * p.T) = p.P * p.P - 4 * (p.T * (p.P - p.T)) := by grind
  refine ⟨?_, ?_, ?_⟩ <;> omega

end Guion

#print axioms Guion.tono_ok
