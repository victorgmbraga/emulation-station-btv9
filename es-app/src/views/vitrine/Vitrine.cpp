#include "views/vitrine/Vitrine.h"

#include "math/Transform4x4f.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "FileData.h"
#include "Settings.h"
#include "SystemData.h"
#include "ThemeData.h"
#include <algorithm>
#include <cmath>

namespace Vitrine
{

bool ativa()
{
	static const bool a = Settings::getInstance()->getString("Interface") == "vitrine";
	return a;
}

float u(float px)
{
	return px * Renderer::getScreenHeight() / 1080.0f;
}

std::shared_ptr<Font> fonte(float px, Peso peso)
{
	return Font::get((int)(u(px) + 0.5f), peso == SEMI ? ":/Figtree-SemiBold.ttf" : ":/Figtree-Medium.ttf");
}

SystemData* sistemaMidia()
{
	for(auto s : SystemData::sSystemVector)
		if(s->getName() == "midia")
			return s;
	return nullptr;
}

std::vector<SystemData*> abas(SystemData* atual)
{
	std::vector<SystemData*> favoritos, nativos, outros;
	for(auto s : SystemData::sSystemVector)
	{
		if(s->getName() == "midia" || (s != atual && s->getDisplayedGameCount() == 0))
			continue;
		if(s->getName() == "favorites")
			favoritos.push_back(s);
		else if(s->getName() == "nativos")
			nativos.push_back(s);
		else
			outros.push_back(s);
	}
	favoritos.insert(favoritos.end(), nativos.begin(), nativos.end());
	favoritos.insert(favoritos.end(), outros.begin(), outros.end());
	return favoritos;
}

std::string nomeCurto(SystemData* s)
{
	const std::shared_ptr<ThemeData>& tema = s->getTheme();
	if(tema)
	{
		const ThemeData::ThemeElement* e = tema->getElement("system", "minui_nome", "text");
		if(e && e->has("text"))
			return e->get<std::string>("text");
	}
	return s->getFullName();
}

std::string titulo(FileData* f)
{
	std::string t = Utils::String::removeParenthesis(f->getName());
	if(t.empty())
		t = f->getName();
	// "Legend of Zelda, The - A Link to the Past" -> "The Legend of Zelda - A Link to the Past"
	for(const char* artigo : { "The", "A", "An" })
	{
		const std::string fim = std::string(", ") + artigo;
		const size_t p = t.find(fim);
		if(p != std::string::npos && (p + fim.size() == t.size() || t.compare(p + fim.size(), 3, " - ") == 0))
		{
			t = std::string(artigo) + " " + t.substr(0, p) + t.substr(p + fim.size());
			break;
		}
	}
	return t;
}

std::string imagem(FileData* f)
{
	const std::string rom = f->getSourceFileData()->getPath();
	return Utils::FileSystem::getParent(rom) + "/media/" + Utils::FileSystem::getStem(rom) + ".png";
}

std::string cabe(const std::shared_ptr<Font>& f, const std::string& texto, float maxW)
{
	if(f->sizeText(texto).x() <= maxW)
		return texto;
	std::string t = texto;
	while(!t.empty())
	{
		// tira um caractere UTF-8 inteiro
		do { const bool cont = ((unsigned char)t.back() & 0xC0) == 0x80; t.pop_back(); if(!cont) break; } while(!t.empty());
		while(!t.empty() && (t.back() == ' ' || t.back() == '-'))
			t.pop_back();
		if(f->sizeText(t + "...").x() <= maxW)
			break;
	}
	return t + "...";
}

unsigned int comAlfa(unsigned int cor, float alfa)
{
	const float a = std::max(0.0f, std::min(1.0f, alfa));
	return (cor & 0xFFFFFF00) | (unsigned int)((cor & 0xFF) * a + 0.5f);
}

// pontos do contorno: cada canto tem PASSOS+1 pontos, no sentido horário a partir do canto superior esquerdo
static const int PASSOS = 6;
static const int PONTOS = 4 * (PASSOS + 1);

static void borda(Vector2f* p, float x, float y, float w, float h, float r)
{
	r = std::max(0.0f, std::min(r, std::min(w, h) / 2));
	const float cx[4] = { x + r, x + w - r, x + w - r, x + r };
	const float cy[4] = { y + r, y + r, y + h - r, y + h - r };
	for(int c = 0; c < 4; c++)
		for(int i = 0; i <= PASSOS; i++)
		{
			const float a = (float)M_PI * (1.0f + c * 0.5f + 0.5f * i / PASSOS);
			p[c * (PASSOS + 1) + i] = Vector2f(cx[c] + cosf(a) * r, cy[c] + sinf(a) * r);
		}
}

static void faixa(const Vector2f* a, const Vector2f* b, unsigned int ca, unsigned int cb)
{
	Renderer::Vertex v[PONTOS * 2 + 2];
	for(int i = 0; i <= PONTOS; i++)
	{
		v[i * 2]     = { a[i % PONTOS], Vector2f(0, 0), ca };
		v[i * 2 + 1] = { b[i % PONTOS], Vector2f(0, 0), cb };
	}
	Renderer::drawTriangleStrips(v, PONTOS * 2 + 2);
}

void cartao(unsigned int tex, float x, float y, float w, float h, float raio, unsigned int cor)
{
	const unsigned int c0 = Renderer::convertColor(cor), c1 = Renderer::convertColor(cor & 0xFFFFFF00);
	Vector2f dentro[PONTOS], fora[PONTOS];
	borda(dentro, x + 0.5f, y + 0.5f, w - 1, h - 1, raio - 0.5f);
	borda(fora, x - 0.5f, y - 0.5f, w + 1, h + 1, raio + 0.5f);

	auto uv = [&](const Vector2f& p) { return Vector2f((p.x() - x) / w, 1.0f - (p.y() - y) / h); };

	Renderer::bindTexture(tex);

	// miolo: liga o lado esquerdo ao direito, de cima para baixo
	Renderer::Vertex v[PONTOS];
	int n = 0;
	const int L = PASSOS + 1;
	for(int i = L - 1; i >= 0; i--) // cantos de cima
	{
		const Vector2f &e = dentro[i], &d = dentro[2 * L - 1 - i];
		v[n++] = { e, uv(e), c0 };
		v[n++] = { d, uv(d), c0 };
	}
	for(int i = 0; i < L; i++) // cantos de baixo
	{
		const Vector2f &e = dentro[4 * L - 1 - i], &d = dentro[2 * L + i];
		v[n++] = { e, uv(e), c0 };
		v[n++] = { d, uv(d), c0 };
	}
	Renderer::drawTriangleStrips(v, n);

	// borda de 1 px que some, para não serrilhar
	Renderer::Vertex b[PONTOS * 2 + 2];
	for(int i = 0; i <= PONTOS; i++)
	{
		const Vector2f &a = dentro[i % PONTOS];
		b[i * 2]     = { a, uv(a), c0 };
		b[i * 2 + 1] = { fora[i % PONTOS], uv(a), c1 };
	}
	Renderer::drawTriangleStrips(b, PONTOS * 2 + 2);
}

void contorno(float x, float y, float w, float h, float raio, float espessura, unsigned int cor)
{
	const unsigned int c0 = Renderer::convertColor(cor), c1 = Renderer::convertColor(cor & 0xFFFFFF00);
	Vector2f p[4][PONTOS];
	const float d[4] = { -0.5f, 0.5f, espessura - 0.5f, espessura + 0.5f }; // distância para fora do retângulo
	for(int i = 0; i < 4; i++)
		borda(p[i], x - d[i], y - d[i], w + 2 * d[i], h + 2 * d[i], raio + d[i]);
	Renderer::bindTexture(0);
	faixa(p[0], p[1], c1, c0);
	faixa(p[1], p[2], c0, c0);
	faixa(p[2], p[3], c0, c1);
}

void texto(const std::shared_ptr<Font>& f, TextCache* c, float x, float y, unsigned int cor)
{
	if(!c)
		return;
	Transform4x4f t = Transform4x4f::Identity();
	t.translate(Vector3f(roundf(x), roundf(y), 0));
	Renderer::setMatrix(t);
	c->setColor(cor);
	f->renderTextCache(c);
	Renderer::setMatrix(Transform4x4f::Identity());
}

} // Vitrine
