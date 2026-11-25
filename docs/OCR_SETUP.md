# OCR setup

The image preview uses Windows Imaging Component and does not require an extra
package. Text recognition runs locally through the Tesseract command-line
program; Vektorix does not upload the selected image.

Install Tesseract OCR and make `tesseract.exe` available on `PATH`, or set
`VEKTORIX_TESSERACT_PATH` to its full path. The usual `Program Files` install
location is also checked automatically. The default language is `eng`.
Install the corresponding Tesseract language data alongside it if recognition
fails with a language-data error.

The OCR output is a best-effort transcription, not mathematical-structure
recognition. Review and correct the recognized text before asking the solver to
evaluate it, especially for fractions, superscripts, matrices, and integral or
summation notation.

## Workflow and supported calculations

In the **Gambar / OCR** tab, choose an image, run local OCR, correct the text,
detect numbered problems, and select a problem. Correct the editable candidate
expression and its operation/parameters before calculating. Matrix problems
open the **Matriks 3x3** tab and require entering the matrix values manually.

The OCR workflow connects to expression evaluation, numerical limits,
derivatives, definite/improper integrals, selected symbolic antiderivatives,
finite and convergent infinite sums, real root finding, selected
constant-coefficient second-order ODEs with exponential forcing, complex
arithmetic, and photon energy. These solvers do not reconstruct arbitrary
symbolic solutions; unsupported forms report an error rather than being
silently treated as solved.
