# Lab-5

## Kequirements
C++17

## Run

#### Основной режим — два способа (то, что проверяет check.py)
`solution --method naive input.txt output.txt`
`solution --method ac    input.txt output.txt`
`solution --method kmp   input.txt output.txt`   # повышенный уровень

#### Генератор входа
`solution --gen 1000 --seed 43342 --size 200000 bench_k1000.in`

#### Худший случай для naive
`solution --worst 100000 worst_100k.in`

#### Генерация + прогон всех методов + сравнение
`solution --run-all 1000 --seed 43342 --size 200000 out_dir`

- `--method naive` — аивный поиск: каждая сигнатура ищется отдельно, данные проходятся K раз; O(n·Σ|sig|) в худшем, ≈ O(n·K) обычно
- `--method ac` — автомат Ахо-Корасика: бор + суффиксные ссылки, все сигнатуры за один проход; O(Σ|sig|·256) построение + O(n + occ) поиск
- `--method kmp` — КМП (Кнута–Морриса–Пратта): для каждой сигнатуры префикс-функция за O(m), поиск без отката за O(n); O(Σ|sig| + n·K), на худшем входе O(n) на сигнатуру вместо O(n²)
- `input.txt` — входной файл
- `output.txt` — выходной файл

## Example
`solution.exe --method sort   input.txt output.txt `
