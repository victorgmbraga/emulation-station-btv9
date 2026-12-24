#include "views/vitrine/VitrineGridView.h"

#include "math/Transform4x4f.h"
#include "math/Vector2i.h"
#include "resources/TextureResource.h"
#include "utils/FileSystemUtil.h"
#include "views/vitrine/Capas.h"
#include "views/vitrine/Vitrine.h"
#include "views/ViewController.h"
#include "InputConfig.h"
#include "PowerSaver.h"
#include "SystemData.h"
#include <SDL_timer.h>
#include <algorithm>
#include <cmath>

using Vitrine::u;

static const int COL = 4;
static const float MARGEM = 96, CW = 408, CH = 306, PASSO_X = 440, PASSO_Y = 400, TOPO = 196;
static const int ESPERA = 400, RITMO = 130, RITMO_RAPIDO = 70, T_ROLA = 140;

bool VitrineGridView::sNasAbas = false;
std::string VitrineGridView::sUltimo;

VitrineGridView::VitrineGridView(Window* window, FileData* root) : BasicGameListView(window, root),
	mRolagem(0), mLinha(0), mDx(0), mDy(0), mRepete(0), mVezes(0)
{
	mFonteAba = Vitrine::fonte(36, Vitrine::MEDIO);
	mFonteNome = Vitrine::fonte(30, Vitrine::MEDIO);
	mFonteNomeFoco = Vitrine::fonte(30, Vitrine::SEMI);
	mJogos = root->getChildrenListToDisplay(); // o construtor da lista básica não chama o populateList daqui
}

void VitrineGridView::abreJogos()
{
	const std::vector<SystemData*> abas = Vitrine::abas();
	if(abas.empty())
		return;
	SystemData* s = abas.front();
	for(auto a : abas)
		if(a->getName() == sUltimo)
			s = a;
	sNasAbas = false;
	ViewController::get()->goToGameList(s);
}

// a vitrine não usa o tema (e não carrega as imagens dele)
void VitrineGridView::onThemeChanged(const std::shared_ptr<ThemeData>& /*theme*/) {}

void VitrineGridView::populateList(const std::vector<FileData*>& files)
{
	mJogos = files;
	mNomes.clear();
	BasicGameListView::populateList(files);
	rola(true);
}

void VitrineGridView::remove(FileData* game, bool deleteFile, bool refreshView)
{
	mJogos.erase(std::remove(mJogos.begin(), mJogos.end(), game), mJogos.end());
	mNomes.clear();
	BasicGameListView::remove(game, deleteFile, refreshView);
}

void VitrineGridView::setCursor(FileData* file, bool refreshListCursorPos)
{
	BasicGameListView::setCursor(file, refreshListCursorPos);
	rola(true);
}

int VitrineGridView::indice()
{
	const auto it = std::find(mJogos.begin(), mJogos.end(), getCursor());
	return it == mJogos.end() ? 0 : (int)(it - mJogos.begin());
}

void VitrineGridView::rola(bool jogado)
{
	const int linha = indice() / COL, ultima = std::max(0, ((int)mJogos.size() - 1) / COL - 1);
	if(linha < mLinha)
		mLinha = linha;
	else if(linha > mLinha + 1)
		mLinha = linha - 1;
	mLinha = std::max(0, std::min(mLinha, ultima));
	if(jogado)
		mRolagem = (float)mLinha;
}

void VitrineGridView::onShow()
{
	BasicGameListView::onShow();
	sUltimo = mRoot->getSystem()->getName();
	mDx = mDy = 0;
	mAbas.clear();
	for(auto s : Vitrine::abas(mRoot->getSystem()))
		mAbas.push_back(std::make_pair(s, std::shared_ptr<TextCache>(mFonteAba->buildTextCache(Vitrine::nomeCurto(s), 0, 0, 0xFFFFFFFF))));
	rola(true);
	PowerSaver::setState(true);
}

void VitrineGridView::onHide()
{
	BasicGameListView::onHide();
	mDx = mDy = 0;
	PowerSaver::setState(true);
}

void VitrineGridView::trocaConsole(int d)
{
	const std::vector<SystemData*> abas = Vitrine::abas(mRoot->getSystem());
	const int n = (int)abas.size();
	const int i = (int)(std::find(abas.begin(), abas.end(), mRoot->getSystem()) - abas.begin());
	if(n > 1)
		ViewController::get()->goToGameList(abas[(i + d + n) % n]);
}

bool VitrineGridView::move(int dx, int dy)
{
	const int n = (int)mJogos.size(), i = indice();
	int novo = i;
	if(dx)
	{
		if((dx < 0 && i % COL > 0) || (dx > 0 && i % COL < COL - 1))
			novo = i + dx;
	}
	else if(dy < 0 && i < COL)
	{
		if(mVezes == 0) // segurar para cima para no alto; só um toque novo entra nas abas
			sNasAbas = true;
		return false;
	}
	else if(dy)
		novo = (dy > 0 && i / COL < (n - 1) / COL) ? std::min(n - 1, i + COL) : dy < 0 ? i - COL : i;
	if(novo == i || novo < 0 || novo >= n)
		return false;
	mList.setCursor(mJogos[novo]);
	rola(false);
	return true;
}

bool VitrineGridView::input(InputConfig* config, Input input)
{
	static const struct { const char* nome; int dx, dy; } DIRS[] = { { "left", -1, 0 }, { "right", 1, 0 }, { "up", 0, -1 }, { "down", 0, 1 } };
	for(auto& d : DIRS)
	{
		if(!config->isMappedLike(d.nome, input))
			continue;
		mDx = mDy = 0;
		mVezes = 0;
		if(input.value)
		{
			if(sNasAbas)
			{
				if(d.dx)
					trocaConsole(d.dx);
				else if(d.dy > 0)
					sNasAbas = false;
				PowerSaver::setState(true);
				return true;
			}
			move(d.dx, d.dy);
			mDx = d.dx;
			mDy = d.dy;
			mRepete = -ESPERA;
		}
		PowerSaver::setState(!mDx && !mDy);
		return true;
	}

	if(input.value)
	{
		for(int d = -1; d <= 1; d += 2)
			if(config->isMappedLike(d < 0 ? "leftshoulder" : "rightshoulder", input))
			{
				trocaConsole(d);
				return true;
			}
		if(sNasAbas && config->isMappedTo("a", input))
		{
			sNasAbas = false;
			return true;
		}
		mDx = mDy = 0;
		if(mJogos.empty() && !config->isMappedTo("b", input) && !config->isMappedTo("select", input))
			return true;
	}
	return BasicGameListView::input(config, input);
}

void VitrineGridView::update(int deltaTime)
{
	if(mDx || mDy)
	{
		const int ritmo = mVezes > 8 && mDy ? RITMO_RAPIDO : RITMO;
		mRepete += std::min(deltaTime, ritmo);
		if(mRepete >= ritmo)
		{
			mRepete = 0;
			mVezes++;
			move(mDx, mDy);
		}
	}
	const float falta = mLinha - mRolagem;
	const float passo = (float)std::min(deltaTime, 34) / T_ROLA * std::max(1.0f, fabsf(falta));
	mRolagem = fabsf(falta) <= passo ? (float)mLinha : mRolagem + (falta > 0 ? passo : -passo);
}

const VitrineGridView::Nome& VitrineGridView::nome(int i)
{
	Nome& n = mNomes[i];
	if(!n.normal)
	{
		std::string t = Vitrine::titulo(mJogos[i]);
		// versões do mesmo jogo ("Arcade Mode" e "Simulation Mode") continuam com o nome completo
		for(int v = i - 1; v <= i + 1; v += 2)
			if(v >= 0 && v < (int)mJogos.size() && Vitrine::titulo(mJogos[v]) == t)
			{
				t = mJogos[i]->getName();
				break;
			}
		n.normal.reset(mFonteNome->buildTextCache(Vitrine::cabe(mFonteNome, t, u(CW)), 0, 0, 0xC9C7C1FF));
		n.foco.reset(mFonteNomeFoco->buildTextCache(Vitrine::cabe(mFonteNomeFoco, t, u(CW)), 0, 0, 0xFFFFFFFF));
		n.dentro.reset(mFonteNome->buildTextCache(mFonteNome->wrapText(t, u(CW - 60)), Vector2f(0, 0), 0xC9C7C1FF, u(CW - 60), ALIGN_CENTER));
	}
	return n;
}

void VitrineGridView::render(const Transform4x4f& /*parentTrans*/)
{
	Capas::get()->quadro();
	Renderer::setMatrix(Transform4x4f::Identity());
	const float W = mSize.x(), H = mSize.y();
	Renderer::drawRect(0.0f, 0.0f, W, H, 0x0B0C0EFF, 0x0B0C0EFF, false, Renderer::Blend::ONE, Renderer::Blend::ZERO);

	// abas: a faixa desliza para manter a atual à vista
	float x = 0, atualX = 0, atualW = 0, total = 0;
	for(auto& a : mAbas)
	{
		if(a.first == mRoot->getSystem())
		{
			atualX = x;
			atualW = a.second->metrics.size.x();
		}
		x += a.second->metrics.size.x() + u(52);
	}
	total = x - u(52);
	const float util = W - 2 * u(MARGEM);
	const float desloca = total <= util ? 0 : std::max(0.0f, std::min(total - util, atualX + atualW / 2 - util / 2));
	x = u(MARGEM) - desloca;
	for(auto& a : mAbas)
	{
		const float w = a.second->metrics.size.x();
		if(x + w > 0 && x < W)
			Vitrine::texto(mFonteAba, a.second.get(), x, u(64), a.first == mRoot->getSystem() ? 0xFFFFFFFF : 0x96958FFF);
		x += w + u(52);
	}
	const float ax = u(MARGEM) - desloca + atualX;
	if(sNasAbas)
		Vitrine::contorno(ax - u(18), u(66), atualW + u(36), u(56), u(28), u(4), 0xFFFFFFFF);
	else
		Vitrine::cartao(0, ax, u(122), atualW, u(5), u(2.5f), 0xFFFFFFFF);

	if(mJogos.empty())
	{
		std::unique_ptr<TextCache> c(mFonteAba->buildTextCache("Nenhum jogo aqui", 0, 0, 0xC9C7C1FF));
		Vitrine::texto(mFonteAba, c.get(), u(MARGEM), u(TOPO), 0xC9C7C1FF);
		return;
	}

	const int foco = sNasAbas ? -1 : indice();
	const int n = (int)mJogos.size();
	const float cw = roundf(u(CW)), ch = roundf(u(CH));
	const int primeira = std::max(0, (int)floorf(mRolagem)), ultima = (int)ceilf(mRolagem) + 2;
	auto capa = [&](int i) { return Capas::get()->pede(Vitrine::imagem(mJogos[i]), Capas::COBRIR, (int)cw, (int)ch); };

	Renderer::pushClipRect(Vector2i(0, (int)u(168)), Vector2i((int)W, (int)(H - u(168))));
	for(int i = primeira * COL; i < std::min(n, (ultima + 1) * COL); i++)
	{
		const float cx = roundf(u(MARGEM + (i % COL) * PASSO_X)), cy = roundf(u(TOPO + (i / COL - mRolagem) * PASSO_Y));
		if(cy > H || cy + u(PASSO_Y) < u(168))
			continue;
		const Nome& nm = nome(i);
		const bool pasta = mJogos[i]->getType() != GAME;
		std::shared_ptr<Capas::Capa> c;
		if(!pasta)
			c = capa(i);
		const bool pronta = c && c->estado == Capas::Capa::PRONTA;
		const float a = pronta ? std::min(1.0f, (SDL_GetTicks() - c->desde) / 120.0f) : 0;
		if(a < 1)
			Vitrine::cartao(0, cx, cy, cw, ch, u(20), 0x1B1D21FF);
		if(pronta)
			Vitrine::cartao(c->tex, cx, cy, cw, ch, u(20), Vitrine::comAlfa(0xFFFFFFFF, a));
		else if(pasta || c->estado == Capas::Capa::FALHOU)
			Vitrine::texto(mFonteNome, nm.dentro.get(), cx + u(30), cy + (ch - nm.dentro->metrics.size.y()) / 2, 0xC9C7C1FF);

		if(i == foco)
			Vitrine::contorno(cx - u(5), cy - u(5), cw + u(10), ch + u(10), u(25), u(6), 0xFFFFFFFF);
		Vitrine::texto(i == foco ? mFonteNomeFoco : mFonteNome, (i == foco ? nm.foco : nm.normal).get(), cx, cy + ch + u(12), i == foco ? 0xFFFFFFFF : 0xC9C7C1FF);

		if(!pasta && mJogos[i]->metadata.get("favorite") == "true")
		{
			if(!mCoracao)
			{
				mCoracao = TextureResource::get(":/heart_filled.svg");
				mCoracao->rasterizeAt((size_t)u(34), (size_t)u(34));
			}
			const float s = u(34), hx = cx + cw - s - u(16), hy = cy + u(16);
			Vitrine::cartao(0, hx - u(9), hy - u(9), s + u(18), s + u(18), u(26), 0x0B0C0EB0);
			if(mCoracao->bind())
			{
				const unsigned int branco = 0xFFFFFFFF;
				const Renderer::Vertex v[4] = { { Vector2f(hx, hy), Vector2f(0, 1), branco }, { Vector2f(hx, hy + s), Vector2f(0, 0), branco },
					{ Vector2f(hx + s, hy), Vector2f(1, 1), branco }, { Vector2f(hx + s, hy + s), Vector2f(1, 0), branco } };
				Renderer::drawTriangleStrips(v, 4);
			}
		}
	}
	Renderer::popClipRect();

	// linhas vizinhas lidas antes de aparecer
	for(int l : { mLinha + 3, mLinha - 1 })
		for(int i = l * COL; l >= 0 && i < std::min(n, (l + 1) * COL); i++)
			if(mJogos[i]->getType() == GAME)
				capa(i);

	while(mNomes.size() > 60)
		mNomes.erase(mNomes.begin()->first < primeira * COL - 8 ? mNomes.begin() : std::prev(mNomes.end()));
}
