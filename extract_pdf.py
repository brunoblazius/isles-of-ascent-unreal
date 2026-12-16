from pypdf import PdfReader
path = r"C:\Users\Bruno Blazius\Project\isles-of-ascent-unreal\Isles_of_Ascent_Plano.pdf"
r = PdfReader(path)
print("Pages:", len(r.pages))
for i, p in enumerate(r.pages):
    t = p.extract_text() or ""
    print(f"\n===PAGINA {i+1}===\n{t}")
