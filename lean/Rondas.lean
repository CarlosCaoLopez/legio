/-
  Rondas modulares en forma normal.

  Un PDF puede traer una función PostScript con miles de rondas
      (x, y) → (y, x + y² + k)      o      (x, y) → (y, x + c·y + k)      (mod p)
  Aquí se demuestra que:
   1. toda racha de rondas lineales se compone, al compilar, en una sola aplicación afín;
   2. cada cuadrado con las lineales que lo siguen es UN paso  (u, t) → (t, t² + b·u + d);
   3. ese paso es exacto en float32 si |t|, |u|, |b|, |d| ≤ 2896. Como el cociente redondeado se
      desvía como mucho 2 del resto centrado, basta p ≤ 5787; el C lo comprueba.

  No se demuestra el compilador de coeficientes, sino las igualdades (`Enlace`) que el C comprueba
  en cada paso con enteros módulo p. Si alguna falla, se usa el intérprete normal.
  Sin Mathlib. Lean 4.35.0.
-/
open Lean.Grind

namespace Rondas
variable {F : Type} [CommRing F]

/-! ## Lo que dice el PDF -/

inductive Ronda (F : Type) where
  | cuad (k : F)
  | lin (c k : F)

def Ronda.aplica : Ronda F → F × F → F × F
  | .cuad k, (x, y) => (y, x + y * y + k)
  | .lin c k, (x, y) => (y, x + c * y + k)

/-! ## 1. Un cuadrado y las lineales que lo siguen forman un bloque -/

/-- Con `a` = argumento del cuadrado y `z = x + a² + k`: `(x', a') = N·(a, z) + w`. -/
structure Bloque (F : Type) where
  (k n11 n12 n21 n22 w1 w2 : F)

def Bloque.aplica (b : Bloque F) (s : F × F) : F × F :=
  let a := s.2
  let z := s.1 + a * a + b.k
  (b.n11 * a + b.n12 * z + b.w1, b.n21 * a + b.n22 * z + b.w2)

/-- El bloque de un cuadrado solo. -/
def Bloque.solo (k : F) : Bloque F := ⟨k, 1, 0, 0, 1, 0, 0⟩

/-- Añadir una ronda lineal al final cuesta operaciones al compilar y ninguna por píxel. -/
def Bloque.mas (b : Bloque F) (c k : F) : Bloque F :=
  ⟨b.k, b.n21, b.n22, b.n11 + c * b.n21, b.n12 + c * b.n22, b.w2, b.w1 + c * b.w2 + k⟩

theorem solo_ok (k : F) (s : F × F) : (Bloque.solo k).aplica s = (Ronda.cuad k).aplica s := by
  obtain ⟨x, y⟩ := s
  simp only [Bloque.solo, Bloque.aplica, Ronda.aplica, Prod.mk.injEq]
  constructor <;> grind

theorem mas_ok (b : Bloque F) (c k : F) (s : F × F) :
    (b.mas c k).aplica s = (Ronda.lin c k).aplica (b.aplica s) := by
  simp only [Bloque.mas, Bloque.aplica, Ronda.aplica, Prod.mk.injEq, true_and]
  grind

/-! ## 2. La forma normal -/

/-- Cómo se lee el estado `(x, a)` en las variables normalizadas: `t = lam·a + mu`,
    `u = lamP·aPrev + muP`, `x = al·a + be·aPrev + ga`. -/
structure Coord (F : Type) where
  (lam mu lamP muP al be ga : F)

def Coord.vale (c : Coord F) (s : F × F) (aPrev u t : F) : Prop :=
  t = c.lam * s.2 + c.mu ∧ u = c.lamP * aPrev + c.muP ∧ s.1 = c.al * s.2 + c.be * aPrev + c.ga

/-- Las igualdades que comprueba el C, una vez por paso y sin mirar ningún píxel. -/
structure Enlace (c : Coord F) (bl : Bloque F) (c2 : Coord F) (b d : F) : Prop where
  e1 : c2.lam * bl.n22 = c.lam * c.lam
  e2 : c2.lam * (bl.n21 + bl.n22 * c.al) = 2 * (c.lam * c.mu)
  e3 : c2.lam * (bl.n22 * c.be) = b * c.lamP
  e4 : c2.lam * (bl.n22 * (c.ga + bl.k) + bl.w2) + c2.mu = c.mu * c.mu + b * c.muP + d
  e5 : c2.lamP = c.lam
  e6 : c2.muP = c.mu
  e7 : c2.al * bl.n22 = bl.n12
  e8 : c2.be = bl.n11 - c2.al * bl.n21
  e9 : c2.ga = bl.w1 - c2.al * bl.w2

-- Tres identidades de anillo, sin hipótesis: solo reordenan sumas.
private theorem id1 (L n21 n22 w2 k al be ga m a p : F) :
    L * (n21 * a + n22 * (al * a + be * p + ga + a * a + k) + w2) + m
      = L * n22 * (a * a) + L * (n21 + n22 * al) * a + L * (n22 * be) * p
        + (L * (n22 * (ga + k) + w2) + m) := by grind
private theorem id2 (l m b lp mp a p d : F) :
    (l * a + m) * (l * a + m) + b * (lp * p + mp) + d
      = l * l * (a * a) + 2 * (l * m) * a + b * lp * p + (m * m + b * mp + d) := by grind
private theorem id3 (al n11 n21 n22 w1 w2 a z : F) :
    al * (n21 * a + n22 * z + w2) + (n11 - al * n21) * a + (w1 - al * w2)
      = n11 * a + al * n22 * z + w1 := by grind

/-- **Un bloque entero es un solo paso normalizado.** -/
theorem paso_ok {c c2 : Coord F} {bl : Bloque F} {b d : F} (h : Enlace c bl c2 b d)
    {s : F × F} {aPrev u t : F} (hv : c.vale s aPrev u t) :
    c2.vale (bl.aplica s) s.2 t (t * t + b * u + d) := by
  obtain ⟨x, a⟩ := s
  obtain ⟨ht, hu, hx⟩ := hv
  simp only at ht hu hx
  refine ⟨?_, ?_, ?_⟩
  · simp only [Bloque.aplica]
    rw [ht, hu, hx, id1, id2, h.e1, h.e2, h.e3, h.e4]
  · rw [h.e5, h.e6]; exact ht
  · simp only [Bloque.aplica]
    rw [h.e8, h.e9, id3, h.e7]

/-- Un programa: bloques con sus coeficientes y coordenadas. -/
structure Paso (F : Type) where
  (bl : Bloque F) (c2 : Coord F) (b d : F)

def Encadena : Coord F → List (Paso F) → Prop
  | _, [] => True
  | c, p :: ps => Enlace c p.bl p.c2 p.b p.d ∧ Encadena p.c2 ps

def original (ps : List (Paso F)) (s : F × F) : F × F := ps.foldl (fun s p => p.bl.aplica s) s
def normal (ps : List (Paso F)) (v : F × F) : F × F :=
  ps.foldl (fun v p => (v.2, v.2 * v.2 + p.b * v.1 + p.d)) v
def ultima (c : Coord F) (ps : List (Paso F)) : Coord F := ps.foldl (fun _ p => p.c2) c

/-- **TEOREMA.** Si el programa encadena, ejecutar la forma normal da el estado del programa
    original, leído en las coordenadas finales. -/
theorem normal_ok (ps : List (Paso F)) (c : Coord F) (h : Encadena c ps)
    (s : F × F) (aPrev u t : F) (hv : c.vale s aPrev u t) :
    ∃ aP, (ultima c ps).vale (original ps s) aP (normal ps (u, t)).1 (normal ps (u, t)).2 := by
  induction ps generalizing c s aPrev u t with
  | nil => exact ⟨aPrev, hv⟩
  | cons p ps ih =>
    obtain ⟨h1, h2⟩ := h
    exact ih p.c2 h2 (p.bl.aplica s) s.2 t _ (paso_ok h1 hv)

/-! ## 3. Exactitud en float32 -/

theorem natAbs_mul_le {x y : Int} {B : Nat} (hx : x.natAbs ≤ B) (hy : y.natAbs ≤ B) :
    (x * y).natAbs ≤ B * B := by
  rw [Int.natAbs_mul]; exact Nat.mul_le_mul hx hy

/-- Todo valor intermedio es un entero de menos de 24 bits: `fma` no redondea nada. -/
theorem cabe_en_float32 {t u b d : Int} (ht : t.natAbs ≤ 2896) (hu : u.natAbs ≤ 2896)
    (hb : b.natAbs ≤ 2896) (hd : d.natAbs ≤ 2896) :
    (b * u + d).natAbs < 2 ^ 24 ∧ (t * t + (b * u + d)).natAbs < 2 ^ 24 := by
  have h1 := natAbs_mul_le ht ht
  have h2 := natAbs_mul_le hb hu
  constructor <;> omega

/-- Restar cualquier múltiplo entero de `p` no cambia el resto: el cociente puede ser aproximado. -/
theorem reduce_ok (v q p : Int) : (v - q * p) % p = v % p := by
  rw [Int.sub_emod, Int.mul_emod_left]; simp

end Rondas

#print axioms Rondas.normal_ok
#print axioms Rondas.mas_ok
#print axioms Rondas.cabe_en_float32
#print axioms Rondas.reduce_ok
