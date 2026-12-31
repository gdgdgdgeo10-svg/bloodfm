#!/bin/bash
set -euo pipefail
app=$(realpath "$(dirname "$0")/foliofm")
dir=$(mktemp -d)
trap 'rm -rf -- "$dir"' EXIT
cd "$dir"
mkdir 'Мои файлы'
printf 'проверка\n' > 'Мои файлы/текст'
printf 'важно' > занято
"$app" --cli > log <<'INPUT'
mkdir ещё
cp Мои файлы
ещё/копия
mv ещё/копия
данные
cp данные/текст
занято
zip данные
tar Мои файлы
lszip данные.zip
x данные.zip
x Мои файлы.tar.gz
q
INPUT
test "$(cat занято)" = важно
test ! -e ещё/копия
cmp данные/текст 'Мои файлы/текст'
cmp данные.zip.out/данные/текст 'Мои файлы/текст'
cmp 'Мои файлы.tar.gz.out/Мои файлы/текст' 'Мои файлы/текст'
printf 'изменено' > данные/текст
"$app" --cli >> log <<'INPUT'
zip данные
x данные.zip
q
INPUT
cmp данные.zip.out/данные/текст 'Мои файлы/текст'
bsdtar -xOf данные.zip данные/текст | cmp - 'Мои файлы/текст'
printf 'broken' > broken.zip
printf 'x broken.zip\nq\n' | "$app" --cli > log 2> err
grep -q 'Распаковка не завершена' err
test ! -e broken.zip.out
test -z "$(find . -maxdepth 1 -name '.foliofm.*' -print -quit)"
echo OK
