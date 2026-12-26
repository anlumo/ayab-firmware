/*!
 * \file page.h
 * \brief Web page that sends data to the module and compares the checksums.
 *
 * This file is part of AYAB.
 *
 *    AYAB is free software: you can redistribute it and/or modify
 *    it under the terms of the GNU General Public License as published by
 *    the Free Software Foundation, either version 3 of the License, or
 *    (at your option) any later version.
 *
 *    AYAB is distributed in the hope that it will be useful,
 *    but WITHOUT ANY WARRANTY; without even the implied warranty of
 *    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *    GNU General Public License for more details.
 *
 *    You should have received a copy of the GNU General Public License
 *    along with AYAB.  If not, see <http://www.gnu.org/licenses/>.
 *
 *    http://ayab-knitting.com
 */
#ifndef PAGE_H_
#define PAGE_H_

// The largest pattern has 200 x 1000 stitches, this is about 25 KB
static const char PAGE[] = R"page(<!DOCTYPE html>
<html lang="en">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>AYAB WiFi test</title>
<style>body { font: 1.2rem sans-serif; margin: 2rem; max-width: 40rem }</style>
<h1>AYAB WiFi test</h1>
<p id="state">Starting...</p>
<script>
const SIZE = 25600, COUNT = 40;
const state = document.getElementById('state');

function checksum(data) {
  let sum = 0;
  for (const byte of data) sum = (Math.imul(sum, 31) + byte) >>> 0;
  return sum;
}

async function run() {
  let wrong = 0, failed = 0;
  const start = performance.now();
  for (let i = 0; i < COUNT; i++) {
    const data = crypto.getRandomValues(new Uint8Array(SIZE));
    try {
      const reply = await fetch('/upload', {
        method: 'POST', body: data, headers: {'Content-Type': 'application/octet-stream'}});
      if (!reply.ok || await reply.text() !== String(checksum(data))) wrong++;
    } catch (error) {
      failed++;
    }
    state.textContent = `File ${i + 1} of ${COUNT}, wrong: ${wrong}, failed: ${failed}`;
  }
  const ms = Math.round(performance.now() - start);
  const result = new URLSearchParams({count: COUNT, size: SIZE, wrong, failed, ms});
  await fetch('/result', {method: 'POST', body: result});
  state.textContent += '. Finished, look at the serial monitor.';
}
run().catch(error => { state.textContent = 'Error: ' + error; });
</script>
</html>
)page";

#endif // PAGE_H_
