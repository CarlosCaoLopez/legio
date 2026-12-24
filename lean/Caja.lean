/-
  Filtro de caja que se suma según sale de inflar, a trozos y desde varios hilos.

  `suma_ok`      Hasta 60.000 bytes seguidos en un `uint32_t` no desbordan, y la suma cabe exacta en un `float` (≤ 2^24).
  `suma16_ok`    Y hasta 256 caben en 16 bits: es lo que se acumula antes de pasarlo a 32.
  `reparto_ok`   Un píxel de origen que no es mayor que uno de destino cae en su columna y, como mucho, en la siguiente; los dos pesos
                 son lo que pisa de cada una y entre los dos suman su ancho: no se pierde ni se inventa luz.
  `trozos_ok`    Da igual cómo se parta la imagen, en qué orden lleguen los trozos y qué hilo sume cada uno.

  Todo sobre enteros. El C suma en `float`: el orden puede cambiar el último bit, y eso no lo cubre ningún teorema. Lean 4.35.0, sin Mathlib.
-/
namespace Caja

def suma (bs : List UInt8) : Nat := (bs.map UInt8.toNat).sum
def acumula (bs : List UInt8) (a : UInt32) : UInt32 := bs.foldl (fun a b => a + b.toUInt32) a

theorem suma_cota (bs : List UInt8) : suma bs ≤ 255 * bs.length := by
  induction bs with
  | nil => simp [suma]
  | cons b bs ih =>
    have h := b.toNat_lt
    simp only [suma, List.map_cons, List.sum_cons, List.length_cons] at *
    omega

theorem acumula_ok (bs : List UInt8) (a : UInt32) (h : a.toNat + suma bs < 2 ^ 32) : (acumula bs a).toNat = a.toNat + suma bs := by
  induction bs generalizing a with
  | nil => simp [acumula, suma]
  | cons b bs ih =>
    have e : suma (b :: bs) = b.toNat + suma bs := by simp [suma]
    have hs : (a + b.toUInt32).toNat = a.toNat + b.toNat := by
      rw [UInt32.toNat_add, UInt8.toNat_toUInt32]; exact Nat.mod_eq_of_lt (by omega)
    have := ih (a + b.toUInt32) (by omega)
    simp only [acumula, List.foldl_cons] at *
    omega

/-- La condición `m < 60000` del C. -/
theorem suma_ok (bs : List UInt8) (h : bs.length ≤ 60000) : (acumula bs 0).toNat = suma bs ∧ suma bs ≤ 2 ^ 24 := by
  have hc := suma_cota bs
  refine ⟨?_, by omega⟩
  have := acumula_ok bs 0 (by simp; omega)
  simpa using this

def acumula16 (bs : List UInt8) (a : UInt16) : UInt16 := bs.foldl (fun a b => a + b.toUInt16) a

/-- Las casillas de 16 bits de `suma_rgb`: 256 vueltas como mucho antes de vaciarlas. -/
theorem suma16_ok (bs : List UInt8) (h : bs.length ≤ 256) : (acumula16 bs 0).toNat = suma bs := by
  have g : ∀ (l : List UInt8) (a : UInt16), a.toNat + suma l < 2 ^ 16 → (acumula16 l a).toNat = a.toNat + suma l := by
    intro l; induction l with
    | nil => intro a _; simp [acumula16, suma]
    | cons b l ih =>
      intro a h
      have e : suma (b :: l) = b.toNat + suma l := by simp [suma]
      have hs : (a + b.toUInt16).toNat = a.toNat + b.toNat := by
        rw [UInt16.toNat_add, UInt8.toNat_toUInt16]; exact Nat.mod_eq_of_lt (by omega)
      have := ih (a + b.toUInt16) (by omega)
      simp only [acumula16, List.foldl_cons] at *
      omega
  have hc := suma_cota bs
  have := g bs 0 (by simp; omega)
  simpa using this

/-- Lo que se pisan `[a, b)` y `[c, d)`. -/
def pisa (a b c d : Int) : Int := max 0 (min b d - max a c)

/-- El píxel `[a, b)`, en unidades donde uno de destino mide `U`; `d` es la columna que calcula `pesos`. -/
theorem reparto_ok {a b U d : Int} (hab : a ≤ b) (hu : b - a ≤ U) (h1 : d * U ≤ a) (h2 : a < d * U + U) :
    (b ≤ d * U + U → pisa a b (d * U) (d * U + U) = b - a ∧ pisa a b (d * U + U) (d * U + 2 * U) = 0) ∧
    (d * U + U < b → pisa a b (d * U) (d * U + U) = d * U + U - a ∧ pisa a b (d * U + U) (d * U + 2 * U) = b - (d * U + U)) ∧
    pisa a b (d * U) (d * U + U) + pisa a b (d * U + U) (d * U + 2 * U) = b - a := by
  unfold pisa; generalize d * U = k at *; omega

/-- Y ninguna otra columna lo ve. -/
theorem reparto_nadie {a b U d e : Int} (hu : b - a ≤ U) (h0 : 0 ≤ U) (h1 : d * U ≤ a) (h2 : a < d * U + U) (he : e < d ∨ d + 1 < e) :
    pisa a b (e * U) (e * U + U) = 0 := by
  have k : e * U + U ≤ d * U ∨ d * U + 2 * U ≤ e * U := by
    rcases he with he | he
    · left; have := Int.mul_le_mul_of_nonneg_right (show e + 1 ≤ d by omega) h0; rw [Int.add_mul] at this; omega
    · right; have := Int.mul_le_mul_of_nonneg_right (show d + 2 ≤ e by omega) h0; rw [Int.add_mul] at this; omega
  unfold pisa; generalize d * U = p at *; generalize e * U = q at *; omega

/-- Lo que suma a una casilla de destino un montón de píxeles, cada uno con su peso. -/
def casilla (ps : List (Int × Int)) : Int := (ps.map fun p => p.1 * p.2).sum

theorem casilla_append (a b : List (Int × Int)) : casilla (a ++ b) = casilla a + casilla b := by simp [casilla]

/-- `hilos`: por cada hilo, los trozos que le han tocado. Si entre todos tienen los píxeles de la imagen, en el orden que sea, el total es el de la imagen. -/
theorem trozos_ok (imagen : List (Int × Int)) (hilos : List (List (List (Int × Int)))) (h : (hilos.flatten.flatten).Perm imagen) :
    (hilos.map fun h => (h.map casilla).sum).sum = casilla imagen := by
  have uno : ∀ ts : List (List (Int × Int)), (ts.map casilla).sum = casilla ts.flatten := by
    intro ts; induction ts with
    | nil => simp [casilla]
    | cons t ts ih => simp only [List.map_cons, List.sum_cons, List.flatten_cons, casilla_append, ih]
  have dos : (hilos.map fun h => (h.map casilla).sum).sum = casilla hilos.flatten.flatten := by
    clear h; induction hilos with
    | nil => simp [casilla]
    | cons t ts ih => simp only [List.map_cons, List.sum_cons, List.flatten_cons, List.flatten_append, casilla_append, uno] at ih ⊢; omega
  rw [dos]
  have hp : ∀ {l m : List (Int × Int)}, l.Perm m → casilla l = casilla m := by
    intro l m hlm; induction hlm with
    | nil => rfl
    | cons x _ ih => simp only [casilla, List.map_cons, List.sum_cons] at *; omega
    | swap x y l => simp only [casilla, List.map_cons, List.sum_cons]; omega
    | trans _ _ i j => exact i.trans j
  exact hp h

end Caja

#print axioms Caja.suma_ok
#print axioms Caja.suma16_ok
#print axioms Caja.reparto_ok
#print axioms Caja.reparto_nadie
#print axioms Caja.trozos_ok
