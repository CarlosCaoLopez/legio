/-
  Recortes circulares por teselas y por grupos, sin raíces: distancias al cuadrado sobre enteros (coma fija).

  `grupo_ok`    Un círculo que cabe en todos los del grupo: quien está dentro de él está dentro de todos.
  `tesela_ok`   Si el centro de la tesela está a D del centro del grupo y D + h ≤ R, con h la media diagonal, la tesela entera
                está dentro de todos los círculos del grupo: no se evalúa ninguno.
  `lejos_ok`    Si está a D o más y D > r + h, la tesela entera está fuera: lo que se pinte después con ese recorte no se ve.

  Lo que NO dice: que las cuentas en `float` del C respeten estas desigualdades. Ahí hay un margen de 0,002 px puesto a mano. Lean 4.35.0, sin Mathlib.
-/
namespace Disco

/-- `(x, y)` está a `r` o menos de `(a, b)`. -/
def cerca (a b r x y : Int) : Prop := (x - a) * (x - a) + (y - b) * (y - b) ≤ r * r

theorem cuadrado_nonneg (a : Int) : 0 ≤ a * a := by
  rcases Int.le_total 0 a with h | h
  · exact Int.mul_nonneg h h
  · exact Int.mul_nonneg_of_nonpos_of_nonpos h h

theorem de_cuadrados {a b : Int} (hb : 0 ≤ b) (h : a * a ≤ b * b) : a ≤ b := by
  refine Int.not_lt.mp fun hn => ?_
  have h1 : b * b ≤ b * a := Int.mul_le_mul_of_nonneg_left (Int.le_of_lt hn) hb
  have h2 : b * a < a * a := Int.mul_lt_mul_of_pos_right hn (by omega)
  omega

/-- Cauchy-Schwarz en el plano, con cotas en vez de raíces. -/
theorem producto_ok {u v s t D R : Int} (hD : 0 ≤ D) (hR : 0 ≤ R) (h1 : u * u + v * v ≤ D * D) (h2 : s * s + t * t ≤ R * R) :
    u * s + v * t ≤ D * R := by
  apply de_cuadrados (Int.mul_nonneg hD hR)
  have hc : (u * s + v * t) * (u * s + v * t) + (u * t - v * s) * (u * t - v * s) = (u * u + v * v) * (s * s + t * t) := by grind
  have h0 := cuadrado_nonneg (u * t - v * s)
  have a1 : (u * u + v * v) * (s * s + t * t) ≤ (D * D) * (s * s + t * t) :=
    Int.mul_le_mul_of_nonneg_right h1 (Int.add_nonneg (cuadrado_nonneg s) (cuadrado_nonneg t))
  have a2 : (D * D) * (s * s + t * t) ≤ (D * D) * (R * R) := Int.mul_le_mul_of_nonneg_left h2 (cuadrado_nonneg D)
  have a3 : D * R * (D * R) = (D * D) * (R * R) := by grind
  omega

/-- La desigualdad triangular. -/
theorem triangular {a b c d D R x y : Int} (hD : 0 ≤ D) (hR : 0 ≤ R) (h1 : cerca a b D c d) (h2 : cerca c d R x y) :
    cerca a b (D + R) x y := by
  unfold cerca at *
  have hp := producto_ok hD hR h1 h2
  have e : (x - a) * (x - a) + (y - b) * (y - b) =
      ((c - a) * (c - a) + (d - b) * (d - b)) + 2 * ((c - a) * (x - c) + (d - b) * (y - d)) + ((x - c) * (x - c) + (y - d) * (y - d)) := by grind
  have f : (D + R) * (D + R) = D * D + 2 * (D * R) + R * R := by grind
  omega

theorem crece {a b r s x y : Int} (hr : 0 ≤ r) (h : r ≤ s) (hc : cerca a b r x y) : cerca a b s x y := by
  unfold cerca at *
  have : r * r ≤ s * s := Int.mul_le_mul h h hr (by omega)
  omega

structure Circulo where
  (x y r : Int)

/-- El círculo `(gx, gy, R)` cabe en todos los de la lista: el certificado que calcula `agrupa`. -/
def cabe (cs : List Circulo) (gx gy R : Int) : Prop := ∀ c ∈ cs, ∃ D, 0 ≤ D ∧ cerca c.x c.y D gx gy ∧ D + R ≤ c.r

theorem grupo_ok {cs : List Circulo} {gx gy R x y : Int} (hR : 0 ≤ R) (h : cabe cs gx gy R) (hp : cerca gx gy R x y) :
    ∀ c ∈ cs, cerca c.x c.y c.r x y := by
  intro c hc
  obtain ⟨D, hD, h1, h2⟩ := h c hc
  exact crece (by omega) h2 (triangular hD hR h1 hp)

/-- `(px, py)`, centro de la tesela; `h`, su media diagonal o más; `D`, cota por arriba de la distancia al grupo. -/
theorem tesela_ok {cs : List Circulo} {gx gy R px py D h x y : Int} (hD : 0 ≤ D) (hh : 0 ≤ h) (hg : cabe cs gx gy R)
    (hc : cerca gx gy D px py) (hs : D + h ≤ R) (hq : cerca px py h x y) : ∀ c ∈ cs, cerca c.x c.y c.r x y :=
  grupo_ok (by omega) hg (crece (by omega) hs (triangular hD hh hc hq))

theorem lejos_ok {cx cy r px py D h x y : Int} (hr : 0 ≤ r) (hh : 0 ≤ h) (hc : D * D ≤ (px - cx) * (px - cx) + (py - cy) * (py - cy))
    (hs : r + h < D) (hq : cerca px py h x y) : ¬ cerca cx cy r x y := by
  intro hi
  have hq' : cerca x y h px py := by unfold cerca at *; grind
  have ht := triangular hr hh hi hq'
  unfold cerca at ht
  have : (r + h) * (r + h) < D * D := by
    have a : (r + h) * (r + h) ≤ (r + h) * D := Int.mul_le_mul_of_nonneg_left (Int.le_of_lt hs) (by omega)
    have b : (r + h) * D < D * D := Int.mul_lt_mul_of_pos_right hs (by omega)
    omega
  omega

/-- Los puntos de una tesela de lado `2l` están a `h` o menos del centro si `2·l² ≤ h²`. -/
theorem diagonal_ok {l h px py x y : Int} (hd : 2 * (l * l) ≤ h * h) (h1 : px - l ≤ x) (h2 : x ≤ px + l) (h3 : py - l ≤ y) (h4 : y ≤ py + l) :
    cerca px py h x y := by
  have k : ∀ t : Int, -l ≤ t → t ≤ l → t * t ≤ l * l := by
    intro t a b
    have h0 : 0 ≤ (l - t) * (l + t) := Int.mul_nonneg (by omega) (by omega)
    have h5 : (l - t) * (l + t) = l * l - t * t := by grind
    omega
  have a := k (x - px) (by omega) (by omega)
  have b := k (y - py) (by omega) (by omega)
  unfold cerca; omega

end Disco

#print axioms Disco.grupo_ok
#print axioms Disco.tesela_ok
#print axioms Disco.lejos_ok
#print axioms Disco.diagonal_ok
