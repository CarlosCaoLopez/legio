/-
  Deshacer el predictor PNG de una imagen por tramos, sin tener la fila de arriba.

  La máquina lee un byte cada vez: el primero de cada fila es su filtro; los demás, diferencias con lo de la izquierda,
  lo de arriba o las dos cosas. El estado es la fila de arriba, lo que va de la actual y el filtro.

  1. `parte_ok`    Partir los datos por donde sea y seguir con el estado da lo mismo que de una vez.
  2. `arranque_ok` Si una fila lleva filtro 0 (ninguno) o 1 (izquierda), lo que sale desde ella no depende de la de arriba.
  3. `costura_ok`  Tramo del medio hecho sin conocer lo de antes, y cosido por los dos lados = en serie.
  4. `paeth_ok`    La cuenta del C, sin p = a + b - c, elige lo mismo que la definición, y `paeth_cabe`: en 16 bits.

  El C comprueba que el filtro es 4 o menos (si no, la página va a la reserva) y que el tramo del medio empieza en un
  comienzo de fila con filtro 0 o 1. Las diferencias con TIFF (/Predictor 2) son el caso de filtro 1 en todas las filas,
  sin byte de filtro: `tiff_ok`. Lean 4.35.0, sin Mathlib.
-/
namespace Predictor

/-- El elegido por Paeth según el PNG: el más cercano a `a + b - c`, y a igualdad `a`, `b`, `c`. -/
def paeth (a b c : UInt8) : UInt8 :=
  let p : Int := a.toNat + b.toNat - c.toNat
  let pa := (p - a.toNat).natAbs; let pb := (p - b.toNat).natAbs; let pc := (p - c.toNat).natAbs
  if pa ≤ pb ∧ pa ≤ pc then a else if pb ≤ pc then b else c

/-- Lo que se suma a la diferencia: `a` la izquierda, `b` arriba, `c` arriba a la izquierda. -/
def prevision (f : UInt8) (a b c : UInt8) : UInt8 :=
  if f = 0 then 0 else if f = 1 then a else if f = 2 then b
  else if f = 3 then UInt8.ofNat ((a.toNat + b.toNat) / 2) else paeth a b c

/-- `filtro = none`: el siguiente byte es el filtro de la fila. -/
structure Estado where
  ant : List UInt8
  act : List UInt8
  filtro : Option UInt8

/-- El byte de la columna `k`, `nc` a la izquierda; antes del borde, cero. -/
def izq (nc : Nat) (l : List UInt8) (k : Nat) : UInt8 := if k < nc then 0 else l.getD (k - nc) 0

def valor (nc : Nat) (f : UInt8) (ant act : List UInt8) (x : UInt8) : UInt8 :=
  x + prevision f (izq nc act act.length) (ant.getD act.length 0) (izq nc ant act.length)

/-- Un byte de los datos: el estado nuevo y lo que sale (nada si era un filtro). `w`: bytes por fila. -/
def paso (nc w : Nat) (e : Estado) (x : UInt8) : Estado × List UInt8 :=
  match e.filtro with
  | none => ({ e with filtro := some x }, [])
  | some f =>
    let v := valor nc f e.ant e.act x
    if e.act.length + 1 = w then (⟨e.act ++ [v], [], none⟩, [v]) else (⟨e.ant, e.act ++ [v], some f⟩, [v])

def corre (nc w : Nat) (e : Estado) : List UInt8 → Estado × List UInt8
  | [] => (e, [])
  | x :: xs => let r := paso nc w e x; let q := corre nc w r.1 xs; (q.1, r.2 ++ q.2)

theorem parte_ok (nc w : Nat) (e : Estado) (xs ys : List UInt8) :
    corre nc w e (xs ++ ys) =
      ((corre nc w (corre nc w e xs).1 ys).1, (corre nc w e xs).2 ++ (corre nc w (corre nc w e xs).1 ys).2) := by
  induction xs generalizing e with
  | nil => simp [corre]
  | cons x xs ih => simp only [List.cons_append, corre, ih, List.append_assoc]

/-- Dos estados que solo pueden diferir en la fila de arriba, y solo mientras el filtro no la mire. -/
def Igual (e d : Estado) : Prop :=
  e.act = d.act ∧ e.filtro = d.filtro ∧ (e.ant = d.ant ∨ ∃ f, e.filtro = some f ∧ (f = 0 ∨ f = 1))

theorem valor_sin_arriba (nc : Nat) (f : UInt8) (hf : f = 0 ∨ f = 1) (a b act : List UInt8) (x : UInt8) :
    valor nc f a act x = valor nc f b act x := by
  rcases hf with rfl | rfl <;> simp [valor, prevision]

theorem paso_igual (nc w : Nat) (e d : Estado) (h : Igual e d) (x : UInt8) :
    Igual (paso nc w e x).1 (paso nc w d x).1 ∧ (paso nc w e x).2 = (paso nc w d x).2 := by
  obtain ⟨ea, ec, ef⟩ := e; obtain ⟨da, dc, df⟩ := d
  obtain ⟨h1, h2, h3⟩ := h; simp only at h1 h2 h3; subst h1; subst h2
  cases ef with
  | none =>
    have : ea = da := by rcases h3 with h | ⟨f, h, _⟩; exact h; cases h
    subst this; exact ⟨⟨rfl, rfl, Or.inl rfl⟩, rfl⟩
  | some f =>
    have hv : valor nc f ea ec x = valor nc f da ec x := by
      rcases h3 with h | ⟨g, h, hg⟩
      · rw [h]
      · cases h; exact valor_sin_arriba nc f hg ea da ec x
    simp only [paso, hv]
    split
    · exact ⟨⟨rfl, rfl, Or.inl rfl⟩, rfl⟩
    · exact ⟨⟨rfl, rfl, h3⟩, rfl⟩

theorem corre_igual (nc w : Nat) (xs : List UInt8) (e d : Estado) (h : Igual e d) :
    Igual (corre nc w e xs).1 (corre nc w d xs).1 ∧ (corre nc w e xs).2 = (corre nc w d xs).2 := by
  induction xs generalizing e d with
  | nil => exact ⟨h, rfl⟩
  | cons x xs ih =>
    have p := paso_igual nc w e d h x
    have q := ih _ _ p.1
    exact ⟨q.1, by simp only [corre, p.2, q.2]⟩

/-- Al empezar una fila. -/
def inicio (ant : List UInt8) : Estado := ⟨ant, [], none⟩

/-- **Una fila con filtro 0 o 1 no necesita la de arriba**, ni nada de lo que viene detrás. -/
theorem arranque_ok (nc w : Nat) (f : UInt8) (hf : f = 0 ∨ f = 1) (xs a b : List UInt8) :
    Igual (corre nc w (inicio a) (f :: xs)).1 (corre nc w (inicio b) (f :: xs)).1 ∧
    (corre nc w (inicio a) (f :: xs)).2 = (corre nc w (inicio b) (f :: xs)).2 := by
  have h : Igual (paso nc w (inicio a) f).1 (paso nc w (inicio b) f).1 := ⟨rfl, rfl, Or.inr ⟨f, rfl, hf⟩⟩
  have q := corre_igual nc w xs _ _ h
  exact ⟨q.1, by simp only [corre, q.2]; rfl⟩

/-- **Coser**: `A` lo de antes, `f :: B` el tramo que se deshizo sin conocer la fila de arriba, `C` lo que sigue y se hace
    con el estado que dejó ese tramo. Si `A` acaba en un comienzo de fila, sale lo mismo que en serie. -/
theorem costura_ok (nc w : Nat) (e : Estado) (A B C : List UInt8) (f : UInt8) (hf : f = 0 ∨ f = 1) (arriba b : List UInt8)
    (hA : (corre nc w e A).1 = inicio arriba) :
    (corre nc w e (A ++ (f :: B ++ C))).2 =
      (corre nc w e A).2 ++ ((corre nc w (inicio b) (f :: B)).2 ++ (corre nc w (corre nc w (inicio b) (f :: B)).1 C).2) := by
  have h := arranque_ok nc w f hf B arriba b
  rw [parte_ok, hA, parte_ok nc w (inicio arriba) (f :: B) C]
  simp only [h.2, (corre_igual nc w C _ _ h.1).2]

/-- Los bytes de datos que deja a medias una fila caben en ella: la columna del C no se sale. -/
theorem columna_ok (nc w : Nat) (hw : 0 < w) (xs : List UInt8) (e : Estado) (h : e.act.length < w) : (corre nc w e xs).1.act.length < w := by
  induction xs generalizing e with
  | nil => exact h
  | cons x xs ih =>
    apply ih
    unfold paso; split
    · exact h
    · split
      · exact hw
      · simp only [List.length_append, List.length_singleton]; omega

/-- `/Predictor 2` de 8 bits: cada byte, más el de su izquierda. Es una fila con filtro 1, y por eso empieza donde se quiera. -/
theorem tiff_ok (nc : Nat) (ant act : List UInt8) (x : UInt8) : valor nc 1 ant act x = x + izq nc act act.length := by
  simp [valor, prevision]

/-- La cuenta del C: `b - c`, `a - c` y su suma. -/
def paeth_c (a b c : UInt8) : UInt8 :=
  let u : Int := b.toNat - c.toNat; let v : Int := a.toNat - c.toNat
  if u.natAbs ≤ v.natAbs ∧ u.natAbs ≤ (u + v).natAbs then a else if v.natAbs ≤ (u + v).natAbs then b else c

theorem paeth_ok (a b c : UInt8) : paeth_c a b c = paeth a b c := by
  have h1 : (a.toNat + b.toNat - c.toNat - a.toNat : Int) = b.toNat - c.toNat := by omega
  have h2 : (a.toNat + b.toNat - c.toNat - b.toNat : Int) = a.toNat - c.toNat := by omega
  have h3 : (a.toNat + b.toNat - c.toNat - c.toNat : Int) = (b.toNat - c.toNat) + (a.toNat - c.toNat) := by omega
  simp only [paeth, paeth_c, h1, h2, h3]

theorem paeth_cabe (a b c : UInt8) :
    ((b.toNat : Int) - c.toNat).natAbs ≤ 255 ∧ ((a.toNat : Int) - c.toNat).natAbs ≤ 255 ∧
    (((b.toNat : Int) - c.toNat) + (a.toNat - c.toNat)).natAbs ≤ 510 := by
  have := a.toNat_lt; have := b.toNat_lt; have := c.toNat_lt; omega

end Predictor
#print axioms Predictor.parte_ok
#print axioms Predictor.arranque_ok
#print axioms Predictor.costura_ok
#print axioms Predictor.columna_ok
#print axioms Predictor.tiff_ok
#print axioms Predictor.paeth_ok
#print axioms Predictor.paeth_cabe
