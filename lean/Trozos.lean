/-
  Interpretar un contenido de cientos de MB a trozos, en paralelo.

  El estado gráfico (matriz, color, pila q/Q) al empezar un trozo depende de todo lo anterior. Se
  resuelve en dos fases: (1) cada núcleo RESUME su trozo sin saber el estado de entrada; (2) una
  pasada corta sobre los resúmenes (cientos, no millones) da el estado real de cada trozo.
  Aquí se demuestra que el resumen hace exactamente lo mismo que ejecutar el trozo.
  Sin Mathlib. Lean 4.35.0.
-/
namespace Trozos

/-- Cambios de estado: componen (`mul`) y actúan sobre un estado (`act`). Matriz, color, grosor... -/
class Cambio (T E : Type) where
  one : T
  mul : T → T → T            -- `mul b a`: primero `a`, luego `b`
  act : T → E → E
  one_act : ∀ e, act one e = e
  mul_act : ∀ b a e, act (mul b a) e = act b (act a e)

inductive Op (T : Type) where
  | q | Q
  | pon (t : T)              -- cm, rg, w, Tf, d...

variable {T E : Type} [Cambio T E]

/-- La norma: ejecutar un operador. `Q` con la pila vacía no hace nada. -/
def paso (s : E × List E) : Op T → E × List E
  | .q => (s.1, s.1 :: s.2)
  | .Q => match s.2 with
    | [] => s
    | e :: es => (e, es)
  | .pon t => (Cambio.act t s.1, s.2)

def ejecuta (ops : List (Op T)) (s : E × List E) : E × List E := ops.foldl paso s

/-- Resumen: `quita` niveles que saca de la pila de entrada, y lo demás relativo al estado de base. -/
structure Resumen (T : Type) where
  (quita : Nat) (cur : T) (pila : List T)

variable (E) in
def Resumen.paso (r : Resumen T) : Op T → Resumen T
  | .q => { r with pila := r.cur :: r.pila }
  | .Q => match r.pila with
    | [] => ⟨r.quita + 1, Cambio.one E, []⟩
    | t :: ts => { r with cur := t, pila := ts }
  | .pon t => { r with cur := Cambio.mul E t r.cur }

variable (E) in
def resume (ops : List (Op T)) : Resumen T := ops.foldl (Resumen.paso E) ⟨0, Cambio.one E, []⟩

/-- Estado de base: el de entrada tras sacar `n` niveles. -/
def base (s : E × List E) : Nat → E
  | 0 => s.1
  | n + 1 => s.2.getD n s.1

def Resumen.aplica (r : Resumen T) (s : E × List E) : E × List E :=
  let b := base s r.quita
  (Cambio.act r.cur b, r.pila.map (Cambio.act · b) ++ s.2.drop r.quita)

theorem paso_ok (r : Resumen T) (o : Op T) (s : E × List E)
    (h : (r.paso E o).quita ≤ s.2.length) : (r.paso E o).aplica s = paso (r.aplica s) o := by
  cases o with
  | q => simp [Resumen.paso, Resumen.aplica, paso]
  | pon t => simp [Resumen.paso, Resumen.aplica, paso, Cambio.mul_act]
  | Q =>
    obtain ⟨n, c, p⟩ := r
    cases p with
    | cons t ts => simp [Resumen.paso, Resumen.aplica, paso]
    | nil =>
      simp only [Resumen.paso] at h
      have hn : n < s.2.length := h
      simp only [Resumen.paso, Resumen.aplica, paso, List.map_nil, List.nil_append,
        List.drop_eq_getElem_cons hn, Cambio.one_act, base]
      simp [List.getD_eq_getElem?_getD, List.getElem?_eq_getElem hn]

theorem quita_mono (r : Resumen T) (ops : List (Op T)) :
    r.quita ≤ (ops.foldl (Resumen.paso E) r).quita := by
  induction ops generalizing r with
  | nil => exact Nat.le_refl _
  | cons o os ih =>
    refine Nat.le_trans ?_ (ih _)
    cases o with
    | q => exact Nat.le_refl _
    | pon t => exact Nat.le_refl _
    | Q => obtain ⟨n, c, p⟩ := r; cases p <;> simp [Resumen.paso]

/-- **TEOREMA.** Aplicar el resumen de un trozo es lo mismo que ejecutarlo, si el trozo no cierra
    más niveles `q` de los que había (si no, el C usa el camino en serie). -/
theorem resume_ok (ops : List (Op T)) (s : E × List E) (h : (resume E ops).quita ≤ s.2.length) :
    (resume E ops).aplica s = ejecuta ops s := by
  have gen : ∀ (ops : List (Op T)) (r : Resumen T),
      (ops.foldl (Resumen.paso E) r).quita ≤ s.2.length →
      (ops.foldl (Resumen.paso E) r).aplica s = ops.foldl paso (r.aplica s) := by
    intro ops
    induction ops with
    | nil => intro r _; rfl
    | cons o os ih =>
      intro r hr
      simp only [List.foldl_cons] at *
      rw [ih _ hr, paso_ok r o s (Nat.le_trans (quita_mono _ os) hr)]
  have := gen ops ⟨0, Cambio.one E, []⟩ h
  rw [resume, this]
  simp [ejecuta, Resumen.aplica, base, Cambio.one_act]

/-- Partir el contenido por cualquier sitio entre operadores no cambia nada. -/
theorem parte_ok (xs ys : List (Op T)) (s : E × List E) :
    ejecuta (xs ++ ys) s = ejecuta ys (ejecuta xs s) := List.foldl_append ..

end Trozos
#print axioms Trozos.resume_ok
