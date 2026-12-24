#include "views/vitrine/VitrineView.h"

#include "math/Transform4x4f.h"
#include "utils/FileSystemUtil.h"
#include "views/vitrine/Vitrine.h"
#include "views/vitrine/VitrineGridView.h"
#include "views/ViewController.h"
#include "FileData.h"
#include "InputConfig.h"
#include "PowerSaver.h"
#include "SystemData.h"
#include <algorithm>
#include <cmath>
#include <ctime>

using Vitrine::u;

static const int MAX_ITENS = 8;   // 8 x 195 + 7 x 24 = a largura útil
static const float TW = 195, TH = 124, VAO = 24, MARGEM = 96;
static const int T_FUNDO = 200, T_ANEL = 120, ESPERA = 400, RITMO = 140;

VitrineView::VitrineView(Window* window) : GuiComponent(window), mCursor(0), mTroca(T_FUNDO), mAnel(0), mDir(0), mRepete(0)
{
	setSize((float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight());
	mFonteTitulo = Vitrine::fonte(84, Vitrine::SEMI);
	mFonteSub = Vitrine::fonte(34, Vitrine::MEDIO);
	mFonteRotulo = Vitrine::fonte(34, Vitrine::SEMI);
	mFonteHora = Vitrine::fonte(38, Vitrine::MEDIO);
	monta();
	if(!mItens.empty())
		mFundo = mItens[0];
}

void VitrineView::monta()
{
	const std::string antes = mCursor < (int)mItens.size() ? mItens[mCursor].chave : "";
	mItens.clear();

	SystemData* midia = Vitrine::sistemaMidia();
	if(midia)
	{
		std::vector<FileData*> apps = midia->getRootFolder()->getFilesRecursive(GAME);
		auto ordem = [](FileData* f) {
			const std::string n = Utils::FileSystem::getStem(f->getPath());
			return n == "YouTube" ? 0 : n == "Kodi" ? 1 : 2;
		};
		std::stable_sort(apps.begin(), apps.end(), [&](FileData* a, FileData* b) { return ordem(a) < ordem(b); });
		for(auto f : apps)
		{
			if((int)mItens.size() >= MAX_ITENS - 2)
				break;
			Item i;
			const bool kodi = Utils::FileSystem::getStem(f->getPath()) == "Kodi";
			i.jogo = f;
			i.app = true;
			i.chave = f->getPath();
			i.rotulo = kodi ? "Filmes" : Vitrine::titulo(f);
			i.imagem = Vitrine::imagem(f);
			if(!Utils::FileSystem::exists(i.imagem))
				i.imagem.clear();
			i.cor = i.imagem.empty() ? 0x1D4E5FFF : 0x17181BFF;
			i.cTitulo.reset(mFonteTitulo->buildTextCache(kodi ? "Filmes e séries" : i.rotulo, 0, 0, 0xF4F3F0FF));
			mItens.push_back(i);
		}
	}
	{
		Item i;
		i.chave = "jogos";
		i.rotulo = "Jogos";
		i.cor = 0xA8432FFF;
		i.cTitulo.reset(mFonteTitulo->buildTextCache(i.rotulo, 0, 0, 0xF4F3F0FF));
		mItens.push_back(i);
	}

	// últimos jogos abertos, de todos os consoles
	std::vector<std::pair<std::string, FileData*>> recentes;
	for(auto s : SystemData::sSystemVector)
	{
		if(s->isCollection() || s == midia)
			continue;
		for(auto f : s->getRootFolder()->getFilesRecursive(GAME))
		{
			const std::string& t = f->metadata.get("lastplayed");
			if(t.size() >= 8 && t[0] >= '1' && t[0] <= '9') // "20261110T001414"; sem data: "0" ou "not-a-date-time"
				recentes.push_back(std::make_pair(t, f));
		}
	}
	std::sort(recentes.begin(), recentes.end(), [](const std::pair<std::string, FileData*>& a, const std::pair<std::string, FileData*>& b) { return a.first > b.first; });
	for(auto& r : recentes)
	{
		if((int)mItens.size() >= MAX_ITENS)
			break;
		Item i;
		i.jogo = r.second;
		i.chave = r.second->getPath();
		i.imagem = Vitrine::imagem(r.second);
		if(!Utils::FileSystem::exists(i.imagem))
			i.imagem.clear();
		const std::string t = Vitrine::titulo(r.second);
		if(i.imagem.empty())
			i.rotulo = Vitrine::cabe(mFonteRotulo, t, u(TW - 24));
		i.cTitulo.reset(mFonteTitulo->buildTextCache(Vitrine::cabe(mFonteTitulo, t, u(1500)), 0, 0, 0xF4F3F0FF));
		i.cSub.reset(mFonteSub->buildTextCache(Vitrine::nomeCurto(r.second->getSystem()), 0, 0, 0xD3D1CBFF));
		mItens.push_back(i);
	}

	for(auto& i : mItens)
		if(i.imagem.empty() && !i.rotulo.empty())
			i.cRotulo.reset(mFonteRotulo->buildTextCache(i.rotulo, 0, 0, 0xF4F3F0FF));

	// mantém o foco no mesmo item, mesmo que ele tenha mudado de lugar (jogo que acabou de fechar)
	mCursor = 0;
	for(int i = 0; i < (int)mItens.size(); i++)
		if(mItens[i].chave == antes)
			mCursor = i;
	mAnel = (float)mCursor;
}

void VitrineView::onShow()
{
	GuiComponent::onShow();
	monta();
	mDir = 0;
	PowerSaver::setState(true);
}

void VitrineView::onHide()
{
	GuiComponent::onHide();
	mDir = 0;
	PowerSaver::setState(true);
}

void VitrineView::move(int d)
{
	mCursor = std::max(0, std::min((int)mItens.size() - 1, mCursor + d));
}

void VitrineView::abre()
{
	const Item& i = mItens[mCursor];
	if(i.jogo)
		ViewController::get()->launch(i.jogo);
	else
		VitrineGridView::abreJogos();
}

bool VitrineView::input(InputConfig* config, Input input)
{
	for(int d = -1; d <= 1; d += 2)
		if(config->isMappedLike(d < 0 ? "left" : "right", input))
		{
			mDir = input.value ? d : 0;
			mRepete = -ESPERA;
			PowerSaver::setState(mDir == 0);
			if(mDir)
				move(d);
			return true;
		}
	if(input.value && config->isMappedTo("a", input))
	{
		mDir = 0;
		abre();
		return true;
	}
	return GuiComponent::input(config, input);
}

void VitrineView::update(int deltaTime)
{
	if(mDir)
	{
		mRepete += std::min(deltaTime, RITMO);
		if(mRepete >= RITMO)
		{
			mRepete = 0;
			move(mDir);
		}
	}

	mTroca = std::min(T_FUNDO, mTroca + std::min(deltaTime, 34));
	const float passo = (float)std::min(deltaTime, 34) / T_ANEL * std::max(1.0f, fabsf(mCursor - mAnel));
	if(fabsf(mCursor - mAnel) <= passo)
		mAnel = (float)mCursor;
	else
		mAnel += mCursor > mAnel ? passo : -passo;

	const time_t agora = time(nullptr);
	char hora[8];
	strftime(hora, sizeof(hora), "%H:%M", localtime(&agora));
	if(mHora != hora)
	{
		mHora = hora;
		mCacheHora.reset(mFonteHora->buildTextCache(mHora, 0, 0, 0xF4F3F0FF));
	}
	GuiComponent::update(deltaTime);
}

// O escurecimento vai na cor dos vértices, no mesmo desenho da imagem: uma camada de tela cheia só.
bool VitrineView::fundo(const Item& item, float alfa)
{
	const float W = mSize.x(), H = mSize.y();
	unsigned int tex = 0, cor = item.cor;
	float u0 = 0, u1 = 1, v0 = 0, v1 = 1;

	if(!item.app && !item.imagem.empty())
	{
		auto c = Capas::get()->pede(item.imagem, Capas::ORIGINAL);
		if(c->estado == Capas::Capa::FILA)
			return false;
		if(c->estado == Capas::Capa::PRONTA)
		{
			// escala inteira que cobre a tela; sobra cortada dos dois lados e, na vertical, mais em cima
			const float k = std::max(1.0f, std::max(ceilf(W / c->w), ceilf(H / c->h)));
			const float vw = W / k / c->w, vh = H / k / c->h;
			u0 = floorf((1 - vw) / 2 * c->w) / c->w;
			u1 = u0 + vw;
			v0 = floorf((1 - vh) * 0.62f * c->h) / c->h;
			v1 = v0 + vh;
			tex = c->tex;
			cor = 0xFFFFFFFF;
		}
	}

	static const float FAIXAS[][2] = { { 0, 0.30f }, { 0.20f, 1 }, { 0.34f, 1 }, { 0.66f, 0.18f }, { 1, 0.07f } };
	Renderer::Vertex v[10];
	for(int i = 0; i < 5; i++)
	{
		const float y = FAIXAS[i][0], b = FAIXAS[i][1];
		const unsigned int c = Renderer::convertColor(
			((unsigned int)((cor >> 24 & 0xFF) * b) << 24) | ((unsigned int)((cor >> 16 & 0xFF) * b) << 16) |
			((unsigned int)((cor >> 8 & 0xFF) * b) << 8) | (unsigned int)(255 * alfa));
		const float t = 1 - (v0 + (v1 - v0) * y);
		v[i * 2]     = { Vector2f(0, H * y), Vector2f(u0, t), c };
		v[i * 2 + 1] = { Vector2f(W, H * y), Vector2f(u1, t), c };
	}
	Renderer::bindTexture(tex);
	Renderer::drawTriangleStrips(v, 10, alfa >= 1 ? Renderer::Blend::ONE : Renderer::Blend::SRC_ALPHA,
		alfa >= 1 ? Renderer::Blend::ZERO : Renderer::Blend::ONE_MINUS_SRC_ALPHA);

	if(item.app && !item.imagem.empty())
	{
		auto c = Capas::get()->pede(item.imagem, Capas::CABER, (int)u(690), (int)u(330));
		if(c->estado == Capas::Capa::PRONTA)
			Vitrine::cartao(c->tex, roundf((W - c->w) / 2), roundf(H * 0.37f - c->h / 2.0f), (float)c->w, (float)c->h, 0, Vitrine::comAlfa(0xFFFFFFFF, alfa));
	}
	return true;
}

void VitrineView::render(const Transform4x4f& /*parentTrans*/)
{
	if(mItens.empty())
		return;
	Capas::get()->quadro();
	Renderer::setMatrix(Transform4x4f::Identity());

	const Item& foco = mItens[mCursor];
	bool pronto = true;
	if(mFundo.chave != foco.chave && mTroca >= T_FUNDO)
	{
		// só troca quando a imagem nova já foi lida: nunca aparece um fundo vazio
		if(!foco.app && !foco.imagem.empty())
			pronto = Capas::get()->pede(foco.imagem, Capas::ORIGINAL)->estado != Capas::Capa::FILA;
		if(pronto)
		{
			mFundoAntes = mFundo;
			mFundo = foco;
			mTroca = 0;
		}
	}
	const float t = (float)mTroca / T_FUNDO;
	if(t < 1)
	{
		fundo(mFundoAntes, 1);
		fundo(mFundo, t);
	}
	else if(!fundo(mFundo, 1))
		Renderer::drawRect(0.0f, 0.0f, mSize.x(), mSize.y(), 0x0B0C0EFF, 0x0B0C0EFF);

	// vizinhos já lidos deixam a troca imediata
	for(int d = -1; d <= 1; d += 2)
		if(mCursor + d >= 0 && mCursor + d < (int)mItens.size() && !mItens[mCursor + d].app && !mItens[mCursor + d].imagem.empty())
			Capas::get()->pede(mItens[mCursor + d].imagem, Capas::ORIGINAL);

	// título do item em foco (não espera o fundo)
	const float yTitulo = u(1080 - 284 - 41 - 84);
	Vitrine::texto(mFonteTitulo, foco.cTitulo.get(), u(MARGEM), yTitulo - u(22), 0xF4F3F0FF);
	Vitrine::texto(mFonteSub, foco.cSub.get(), u(MARGEM), yTitulo + u(84 + 4), 0xD3D1CBFF);

	if(mCacheHora)
		Vitrine::texto(mFonteHora, mCacheHora.get(), mSize.x() - u(MARGEM) - mCacheHora->metrics.size.x(), u(52), 0xF4F3F0FF);

	const float y = u(1080 - 72 - TH), w = roundf(u(TW)), h = roundf(u(TH));
	for(int i = 0; i < (int)mItens.size(); i++)
	{
		const Item& it = mItens[i];
		const float x = roundf(u(MARGEM + i * (TW + VAO)));
		const float a = 0.72f + 0.28f * std::max(0.0f, 1 - fabsf(mAnel - i));
		std::shared_ptr<Capas::Capa> c;
		if(!it.imagem.empty())
			c = it.app ? Capas::get()->pede(it.imagem, Capas::CABER, (int)u(125), (int)u(70)) : Capas::get()->pede(it.imagem, Capas::COBRIR, (int)w, (int)h);
		const bool ok = c && c->estado == Capas::Capa::PRONTA;
		if(it.app || !ok)
			Vitrine::cartao(0, x, y, w, h, u(16), Vitrine::comAlfa(it.cor, a));
		if(ok && it.app)
			Vitrine::cartao(c->tex, roundf(x + (w - c->w) / 2), roundf(y + (h - c->h) / 2), (float)c->w, (float)c->h, 0, Vitrine::comAlfa(0xFFFFFFFF, a));
		else if(ok)
			Vitrine::cartao(c->tex, x, y, w, h, u(16), Vitrine::comAlfa(0xFFFFFFFF, a));
		if(it.cRotulo)
			Vitrine::texto(mFonteRotulo, it.cRotulo.get(), x + (w - it.cRotulo->metrics.size.x()) / 2, y + (h - it.cRotulo->metrics.size.y()) / 2, Vitrine::comAlfa(0xF4F3F0FF, a));
	}
	Vitrine::contorno(u(MARGEM + mAnel * (TW + VAO)) - u(4), y - u(4), w + u(8), h + u(8), u(20), u(5), 0xFFFFFFFF);
}
