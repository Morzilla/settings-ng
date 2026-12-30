/*
 * SPDX-FileCopyrightText: 2009 Ben Cooksley <bcooksley@kde.org>
 * SPDX-FileCopyrightText: 2022 ivan tkachenko <me@ratijas.tk>
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "SidebarMode.h"

#include <KConfigGroup>
#include <KSharedConfig>

#include "MenuItem.h"
#include "MenuModel.h"
#include "MenuProxyModel.h"
#include "ModuleView.h"
#include "computerparts.h"
#include "pageturn.h"
#include "standin.h"
#include "kcmmetadatahelpers.h"
#include "systemsettings-config.h"

#include <KAboutData>
#include <KActionCollection>
#include <KCModuleLoader>
#include <KConfigGroup>
#include <KDescendantsProxyModel>
#include <KLocalizedContext>
#include <KLocalizedString>

#include <KLocalizedQmlContext>
#include <QAction>
#include <QElapsedTimer>
#include <QGraphicsOpacityEffect>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QPluginLoader>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWidget>
#include <QSet>
#include <QStandardPaths>

FocusHackWidget::FocusHackWidget(QWidget *parent)
    : QWidget(parent)
{
}

FocusHackWidget::~FocusHackWidget()
{
}

void FocusHackWidget::focusNext()
{
    focusNextChild();
}

void FocusHackWidget::focusPrevious()
{
    focusPreviousChild();
}

SubcategoryModel::SubcategoryModel(QAbstractItemModel *parentModel, SidebarMode *parent)
    : KSelectionProxyModel(nullptr, parent)
    , m_parentModel(parentModel)
    , m_sidebarMode(parent)
{
    setSourceModel(parentModel);
    setSelectionModel(new QItemSelectionModel(parentModel, this));
    setFilterBehavior(SubTreesWithoutRoots);
}

QString SubcategoryModel::title() const
{
    auto const *mi = m_activeModuleIndex.data(MenuModel::MenuItemRole).value<MenuItem *>();

    if (!mi) {
        return {};
    }

    return mi->name();
}

QIcon SubcategoryModel::icon() const
{
    return m_activeModuleIndex.data(Qt::DecorationRole).value<QIcon>();
}

bool SubcategoryModel::categoryOwnedByKCM() const
{
    return m_activeModuleIndex.data(MenuModel::IsKCMRole).toBool();
}

void SubcategoryModel::setParentIndex(const QModelIndex &activeModule)
{
    selectionModel()->select(activeModule, QItemSelectionModel::ClearAndSelect);
    m_activeModuleIndex = QPersistentModelIndex(activeModule);
    Q_EMIT titleChanged();
    Q_EMIT iconChanged();
    Q_EMIT categoryOwnedByKCMChanged();
}

void SubcategoryModel::loadParentCategoryModule()
{
    auto menuItem = m_activeModuleIndex.data(MenuModel::MenuItemRole).value<MenuItem *>();
    if (menuItem->isLibrary()) {
        m_sidebarMode->loadModule(m_activeModuleIndex);
    }
}

class SidebarMode::Private
{
public:
    Private()
        : quickWidget(nullptr)
        , moduleView(nullptr)
        , collection(nullptr)
        , activeCategoryRow(-1)
        , activeSubCategoryRow(-1)
    {
    }

    QQuickWidget *quickWidget = nullptr;
    SubcategoryModel *subCategoryModel = nullptr;
    FocusHackWidget *mainWidget = nullptr;
    QQuickWidget *placeHolderWidget = nullptr;
    QHBoxLayout *mainLayout = nullptr;
    MenuModel *model = nullptr;
    MenuProxyModel *categorizedModel = nullptr;
    MenuProxyModel *searchModel = nullptr;
    KDescendantsProxyModel *flatModel = nullptr;
    ModuleView *moduleView = nullptr;
    KActionCollection *collection = nullptr;
    QPersistentModelIndex activeCategoryIndex;
    std::shared_ptr<QQmlEngine> engine;
    int activeCategoryRow = -1;
    int activeSubCategoryRow = -1;
    int activeSearchRow = -1;
    bool openedFromSearch = false; // (its row there may be missing for a while)
    qreal headerHeight = 0;
    bool actionMenuVisible = false;
    bool m_defaultsIndicatorsVisible = false;
    Settings config;
    MenuItem *rootItem = nullptr;
    MenuItem *homeItem = nullptr;
    KPluginMetaData metaData;
    QString startupModule;
    QStringList history; // (Settings NG: the pages shown before)
    QStringList takenBack; // (those left for a page that is still on its way: put back if one goes elsewhere)
    PageTurn *turn = nullptr;
    QString shown; // (the page that is seen, by its id)
    QString pageName;
    bool covered = false;
    QSet<QString> prepared;
    qint64 making = 0; // (how long the page on its way took to be made, in milliseconds)
    QSet<QString> opened; // (since the program was started)
    // The pages that come up in no time: kept from one time to the next, for the first click on them too
    QStringList quickPages = KSharedConfig::openStateConfig()->group(QStringLiteral("Pages")).readEntry("Quick", QStringList());
    void remember(const QString &page, bool quick)
    {
        opened.insert(page);
        if (page.isEmpty() || quick == quickPages.contains(page)) {
            return;
        }
        if (quick) {
            quickPages.append(page);
        } else {
            quickPages.removeAll(page);
        }
        KConfigGroup group = KSharedConfig::openStateConfig()->group(QStringLiteral("Pages"));
        group.writeEntry("Quick", quickPages);
        group.sync();
    }
    QStringList startupModuleArgs;
    bool showToolTips = true;
    ApplicationMode applicationMode = SystemSettings;
};

// A page that comes up in less than this (in milliseconds) has no need of anything in its place meanwhile
static constexpr qint64 SlowPage = 150;
// How long one of KDE's is left to settle under the stand-in, at most
static constexpr int SettleTime = 100;

SidebarMode::SidebarMode(QObject *parent,
                         ApplicationMode mode,
                         const QString &startupModule,
                         const QStringList &startupModuleArgs,
                         KActionCollection *actions,
                         MenuItem *homeItem,
                         MenuItem *rootItem)
    : QObject(parent)
    , d(new Private())
{
    d->applicationMode = mode;
    d->startupModule = startupModule;
    d->startupModuleArgs = startupModuleArgs;
    d->collection = actions;
    d->homeItem = homeItem;
    d->rootItem = rootItem;

    qApp->setAttribute(Qt::AA_DontCreateNativeWidgetSiblings);
    qmlRegisterAnonymousType<QAction>("", 1);
    qmlRegisterAnonymousType<QAbstractItemModel>("", 1);
    initEvent();
    connect(moduleView(), &ModuleView::moduleChanged, this, &SidebarMode::viewChanged);

    d->turn = new PageTurn(this);
    connect(d->turn, &PageTurn::cover, this, [this] {
        if (d->placeHolderWidget) {
            d->placeHolderWidget->hide();
        }
        d->covered = true;
        d->moduleView->cover(d->pageName);
        d->moduleView->show();
        Q_EMIT viewChanged(false);
        Q_EMIT canGoBackChanged();
    });
    connect(d->moduleView->standIn(), &StandIn::painted, d->turn, &PageTurn::covered);
    connect(d->turn, &PageTurn::uncover, this, [this] {
        if (d->covered) {
            d->moduleView->uncover();
            d->covered = false;
        }
    });
    if (mode == SystemSettings) {
        // Settings NG: a battery or a touchpad that comes or goes changes the names of the pages that speak of it
        connect(ComputerParts::self(), &ComputerParts::changed, this, [this] {
            fitToComputer(d->rootItem);
        });
        // (and a page that appears or goes, above the one that is open, moves its row)
        for (const auto signal : {&QAbstractItemModel::rowsInserted, &QAbstractItemModel::rowsRemoved}) {
            // (queued: the list moves its own current row first, and would move the one we give it once more)
            connect(d->categorizedModel, signal, this, &SidebarMode::followActiveRow, Qt::QueuedConnection);
        }
        // (the open page itself: before the list goes to the next row by itself, and opens the category that one is in)
        connect(d->categorizedModel, &QAbstractItemModel::rowsAboutToBeRemoved, this, [this](const QModelIndex &parent, int first, int last) {
            if (!parent.isValid() && d->activeCategoryRow >= first && d->activeCategoryRow <= last) {
                d->activeCategoryRow = -1;
                Q_EMIT activeCategoryRowChanged();
            }
        });
    }
}

void SidebarMode::followActiveRow()
{
    // (the page on its way, if there is one)
    const QString shown = d->turn->awaited().isEmpty() ? d->moduleView->activeModuleMetadata().pluginId() : d->turn->awaited();
    MenuItem *item = shown.isEmpty() ? nullptr : rootItem()->descendantForModule(shown);
    if (!item) {
        return;
    }
    // (none, if it is the open page that has no row any more: its touchpad was unplugged. It has one again when that is back)
    const QModelIndex index = d->categorizedModel->mapFromSource(d->model->indexForItem(item));
    const int row = index.parent().isValid() ? index.parent().row() : index.row();
    if (row != d->activeCategoryRow) {
        d->activeCategoryRow = row;
        Q_EMIT activeCategoryRowChanged();
    }
    if (d->openedFromSearch) {
        const int found = d->searchModel->mapFromSource(d->flatModel->mapFromSource(d->model->indexForItem(item))).row();
        if (found != d->activeSearchRow) {
            d->activeSearchRow = found;
            Q_EMIT activeSearchRowChanged();
        }
    }
}

void SidebarMode::fitToComputer(MenuItem *item)
{
    const QList<MenuItem *> children = item->children();
    for (MenuItem *child : children) {
        if (child->menu()) {
            fitToComputer(child);
        } else if (child != homeItem() && child->fitTo(*ComputerParts::self())) {
            updateModelMenuItem(child);
        }
    }
}

SidebarMode::~SidebarMode()
{
    d->config.save();
    delete d;
}

ModuleView *SidebarMode::moduleView() const
{
    return d->moduleView;
}

QWidget *SidebarMode::mainWidget()
{
    if (!d->quickWidget) {
        initWidget();
    }
    return d->mainWidget;
}

QAbstractItemModel *SidebarMode::categoryModel() const
{
    return d->categorizedModel;
}

QAbstractItemModel *SidebarMode::searchModel() const
{
    return d->searchModel;
}

QAbstractItemModel *SidebarMode::subCategoryModel() const
{
    return d->subCategoryModel;
}

void SidebarMode::initEvent()
{
    d->model = new MenuModel(rootItem(), this);
    foreach (MenuItem *child, rootItem()->children()) {
        d->model->addException(child);
    }

    d->categorizedModel = new MenuProxyModel(this);
    d->categorizedModel->setCategorizedModel(true);
    d->categorizedModel->setSourceModel(d->model);
    d->categorizedModel->sort(0);

    d->flatModel = new KDescendantsProxyModel(this);
    d->flatModel->setSourceModel(d->model);

    d->searchModel = new MenuProxyModel(this);
    d->searchModel->setCategorizedModel(true);
    d->searchModel->setSourceModel(d->flatModel);

    d->subCategoryModel = new SubcategoryModel(d->categorizedModel, this);
    d->mainWidget = new FocusHackWidget();
    d->mainWidget->installEventFilter(this);
    d->mainLayout = new QHBoxLayout(d->mainWidget);
    d->mainLayout->setContentsMargins(0, 0, 0, 0);
    d->mainLayout->setSpacing(0);
    d->engine = std::make_shared<QQmlEngine>();
    qApp->setProperty("__qmlEngine", QVariant::fromValue(d->engine.get()));
    d->moduleView = new ModuleView(d->engine, d->mainWidget);
    connect(d->moduleView, &ModuleView::moduleChanged, this, &SidebarMode::moduleLoaded);
    connect(d->moduleView, &ModuleView::moduleSaved, this, &SidebarMode::updateDefaults);
    d->quickWidget = nullptr;
    moduleView()->setFaceType(KPageView::Plain);
    if (d->applicationMode == InfoCenter) {
        d->moduleView->setSaveStatistics(false);
        d->moduleView->setApplyVisible(false);
        d->moduleView->setDefaultsVisible(false);
    }

    if (d->config.highlightNonDefaultSettings()) {
        toggleDefaultsIndicatorsVisibility();
    }
}

QAction *SidebarMode::action(const QString &name) const
{
    return d->collection->action(name);
}

QString SidebarMode::actionIconName(const QString &name) const
{
    return actionIconName(action(name));
}

QString SidebarMode::actionIconName(const QAction *action) const
{
    return action ? action->icon().name() : QString();
}

void SidebarMode::showActionMenu(const QPoint &position)
{
    auto menu = new QMenu();
    connect(menu, &QMenu::aboutToHide, this, [this]() {
        setActionMenuVisible(false);
    });
    menu->setAttribute(Qt::WA_DeleteOnClose);
    // Breeze and Oxygen have rounded corners on menus. They set this attribute in polish()
    // but at that time the underlying surface has already been created where setting this
    // flag makes no difference anymore (Bug 385311)
    menu->setAttribute(Qt::WA_TranslucentBackground);

    const QStringList actionList{QStringLiteral("highlight_changes"),
                                 QStringLiteral("show_irrelevant_modules"),
                                 QStringLiteral("report_bug_in_current_module"),
                                 QStringLiteral("help_report_bug"),
                                 QStringLiteral("help_contents"),
                                 QStringLiteral("help_about_app"),
                                 QStringLiteral("help_about_kde")};

    for (const QString &actionName : actionList) {
        QAction *action = d->collection->action(actionName);
        if (action) {
            menu->addAction(action);
        }
    }

    menu->winId();
    menu->windowHandle()->setTransientParent(d->quickWidget->window()->windowHandle());
    menu->popup(position);
    setActionMenuVisible(true);
}

void SidebarMode::loadModule(const QModelIndex &activeModule, const QStringList &args)
{
    if (!activeModule.isValid()) {
        return;
    }

    auto mi = activeModule.data(MenuModel::MenuItemRole).value<MenuItem *>();

    if (!mi) {
        return;
    }

    turnTo(activeModule, args);
}

bool SidebarMode::turnTo(const QModelIndex &activeModule, const QStringList &args, bool back)
{
    auto mi = activeModule.data(MenuModel::MenuItemRole).value<MenuItem *>();
    if (!mi) {
        return true;
    }
    // (Settings NG: a page by its id, since one of ours and KDE's own may call themselves the same, and the sidebar has names of its own)
    const QString wanted = mi->metaData().pluginId();
    const QString id = wanted.isEmpty() ? QStringLiteral("category:") + mi->name() : wanted;
    const bool same = wanted == d->moduleView->activeModuleMetadata().pluginId() && (!wanted.isEmpty() || mi->name() == d->moduleView->activeModuleName());

    // If we are trying to load a module already open, or that is just being so
    if ((same && d->turn->awaited().isEmpty()) || (d->turn->begun() && d->turn->awaited() == id)) {
        const QVariantList variantArgs(args.cbegin(), args.cend());
        d->moduleView->requestActivation(variantArgs);
        return true;
    }
    // (the same, and another was on its way: that one is not wanted any more)
    if (same && !d->turn->begun()) {
        restoreHistory();
        d->turn->forget();
        // (it may be one that was made and never seen, for the click on the other)
        d->shown = wanted;
        d->pageName = d->moduleView->activeModuleName();
        selectRows(activeModule);
        d->moduleView->requestActivation(QVariantList(args.cbegin(), args.cend()));
        Q_EMIT viewChanged(false);
        Q_EMIT canGoBackChanged();
        return true;
    }

    if (!d->moduleView->resolveChanges()) {
        return false;
    }

    if (!back) {
        restoreHistory();
    }
    selectRows(activeModule);
    d->pageName = mi->name();
    if (!mi->isLibrary() && !mi->isExternalAppModule() && activeModule.model()->rowCount(activeModule) > 0) {
        // (a category that has no page: its first one is opened)
        d->pageName = activeModule.model()->index(0, 0, activeModule).data(MenuModel::MenuItemRole).value<MenuItem *>()->name();
    }
    // Quick: what opens another program, what took no time before, and the first page, that the window comes up with
    const bool quick = mi->isExternalAppModule() || !d->moduleView->window()->isVisible() || d->quickPages.contains(wanted);
    // (KDE's pages get their looks one after the other when they are up: a card that comes, goes and comes again)
    const int settle = wanted.startsWith(QLatin1String("kcm_ng")) ? 0 : SettleTime;
    d->turn->ask(
        id,
        quick,
        [this, index = QPersistentModelIndex(activeModule), wanted, args, back] {
            QElapsedTimer making;
            making.start();
            makePage(index, wanted, args, back);
            d->making = making.elapsed();
        },
        [this, wanted] {
            d->shown = wanted;
            QElapsedTimer showing;
            showing.start();
            if (d->covered) {
                d->moduleView->uncover(); // (which is when it is drawn: a good part of the time)
                d->covered = false;
            }
            // (one that could not be made says nothing of how long it takes)
            if (d->moduleView->activeModuleMetadata().pluginId() == wanted) {
                d->remember(wanted, d->making + showing.elapsed() < SlowPage);
            }
        },
        settle);
    return true;
}

void SidebarMode::makePage(const QPersistentModelIndex &index, const QString &id, const QStringList &args, bool back)
{
    // Settings NG: the page that was open, to go back to
    d->takenBack.clear();
    if (!back && !d->shown.isEmpty() && d->shown != id && (d->history.isEmpty() || d->history.constLast() != d->shown)) {
        d->history.append(d->shown);
        if (d->history.size() > 50) {
            d->history.removeFirst();
        }
        Q_EMIT canGoBackChanged();
    }

    d->moduleView->closeModules();
    if (d->covered) {
        d->moduleView->makeRoom();
    }

    if (index.isValid()) {
        d->moduleView->loadModule(index, args);
    } else if (MenuItem *item = rootItem()->descendantForModule(id)) {
        // (its row was one of a search that has changed since)
        d->moduleView->loadModule(d->model->indexForItem(item), args);
    }
}

void SidebarMode::prepare(const QModelIndex &index)
{
    auto mi = index.data(MenuModel::MenuItemRole).value<MenuItem *>();
    const KPluginMetaData data = mi ? mi->metaData() : KPluginMetaData();
    const QString id = data.pluginId();
    // (the pages of Settings NG alone: KDE's tell the QML engine of types of theirs when they are made, and it would
    // remember that the page could not be loaded without them)
    if (!id.startsWith(QLatin1String("kcm_ng")) || d->prepared.contains(id) || d->opened.contains(id) || !d->turn->awaited().isEmpty()) {
        return;
    }
    d->prepared.insert(id);
    QPluginLoader plugin(data.fileName());
    if (!plugin.load()) {
        return;
    }
    auto component = new QQmlComponent(d->engine.get(), QUrl(QStringLiteral("qrc:/kcm/%1/main.qml").arg(id)), QQmlComponent::Asynchronous, this);
    // (what it was made for stays with the engine)
    if (component->isLoading()) {
        connect(component, &QQmlComponent::statusChanged, component, &QObject::deleteLater);
    } else {
        component->deleteLater();
    }
}

// The pages left by going back, when one does not go there in the end
void SidebarMode::restoreHistory()
{
    while (!d->takenBack.isEmpty()) {
        d->history.append(d->takenBack.takeLast());
    }
    Q_EMIT canGoBackChanged();
}

QString SidebarMode::pageName() const
{
    return d->pageName.isEmpty() ? d->moduleView->activeModuleName() : d->pageName;
}

void SidebarMode::selectRows(const QModelIndex &activeModule)
{
    auto mi = activeModule.data(MenuModel::MenuItemRole).value<MenuItem *>();
    d->openedFromSearch = false;
    if (activeModule.model() == d->categorizedModel) {
        const int newCategoryRow = activeModule.row();

        d->activeCategoryIndex = activeModule;
        d->activeCategoryRow = newCategoryRow;

        d->activeSubCategoryRow = 0;

        d->subCategoryModel->setParentIndex(activeModule);

        if (d->activeSearchRow > -1) {
            d->activeSearchRow = -1;
            Q_EMIT activeSearchRowChanged();
        }
        Q_EMIT activeCategoryRowChanged();
        Q_EMIT activeSubCategoryRowChanged();

    } else if (activeModule.model() == d->subCategoryModel) {
        if (d->activeSearchRow > -1) {
            d->activeSearchRow = -1;
            Q_EMIT activeSearchRowChanged();
        }
        d->activeSubCategoryRow = activeModule.row();
        Q_EMIT activeSubCategoryRowChanged();

    } else if (activeModule.model() == d->searchModel) {
        QModelIndex originalIndex = d->categorizedModel->mapFromSource(d->flatModel->mapToSource(d->searchModel->mapToSource(activeModule)));

        if (originalIndex.isValid()) {
            // are we in a  subcategory of the top categories?
            if (originalIndex.parent().isValid() && mi->parent()->menu()) {
                d->activeCategoryRow = originalIndex.parent().row();
                d->activeSubCategoryRow = originalIndex.row();

                // Is this kcm directly at the top level without a top category?
            } else {
                d->activeCategoryRow = originalIndex.row();
                d->activeSubCategoryRow = -1;
            }

            d->subCategoryModel->setParentIndex(originalIndex.parent().isValid() ? originalIndex.parent() : originalIndex);
            Q_EMIT activeCategoryRowChanged();
            Q_EMIT activeSubCategoryRowChanged();
        }

        d->openedFromSearch = true;
        d->activeSearchRow = activeModule.row();
        Q_EMIT activeSearchRowChanged();

    } else {
        if (d->activeSearchRow > -1) {
            d->activeSearchRow = -1;
            Q_EMIT activeSearchRowChanged();
        }

        QModelIndex flatIndex;

        // search the corresponding item on the main model
        for (int i = 0; i < d->flatModel->rowCount(); ++i) {
            QModelIndex idx = d->flatModel->index(i, 0);
            auto otherMi = idx.data(MenuModel::MenuItemRole).value<MenuItem *>();

            if (mi->metaData().isValid() && otherMi->metaData() == mi->metaData()) {
                flatIndex = idx;
                break;
            }
        }

        if (flatIndex.isValid()) {
            QModelIndex idx = d->categorizedModel->mapFromSource(d->flatModel->mapToSource(flatIndex));

            auto parentMi = idx.parent().data(MenuModel::MenuItemRole).value<MenuItem *>();

            if (idx.isValid()) {
                if (parentMi && parentMi->menu()) {
                    d->subCategoryModel->setParentIndex(idx.parent());
                    d->activeCategoryRow = idx.parent().row();
                    d->activeSubCategoryRow = idx.row();
                } else {
                    d->activeCategoryRow = idx.row();
                    if (d->categorizedModel->rowCount(idx) > 0) {
                        d->subCategoryModel->setParentIndex(idx);
                        d->activeSubCategoryRow = 0;
                    } else {
                        d->subCategoryModel->setParentIndex(QModelIndex());
                        d->activeSubCategoryRow = -1;
                    }
                }
                Q_EMIT activeCategoryRowChanged();
                Q_EMIT activeSubCategoryRowChanged();
            }
        }
    }
}

void SidebarMode::focusNext()
{
    d->mainWidget->focusNext();
}

void SidebarMode::focusPrevious()
{
    d->mainWidget->focusPrevious();
}

void SidebarMode::moduleLoaded()
{
    if (d->placeHolderWidget) {
        d->placeHolderWidget->hide();
    }
    d->moduleView->show();
    if (d->applicationMode == InfoCenter) {
        d->moduleView->setSaveStatistics(false);
        d->moduleView->setApplyVisible(false);
        d->moduleView->setDefaultsVisible(false);
    }
}

void SidebarMode::updateDefaults()
{
    // When the landing page is loaded, we don't have activeCategoryRow and need to reload everything
    if (d->activeCategoryRow < 0) {
        refreshDefaults();
        return;
    }
    QModelIndex categoryIdx = d->categorizedModel->index(d->activeCategoryRow, 0);
    auto item = categoryIdx.data(Qt::UserRole).value<MenuItem *>();
    Q_ASSERT(item);

    // If subcategory exist update from subcategory, unless this category is owned by a kcm
    if (!item->children().isEmpty() && d->activeSubCategoryRow > -1) {
        auto subCateogryIdx = d->subCategoryModel->index(d->activeSubCategoryRow, 0);
        item = subCateogryIdx.data(Qt::UserRole).value<MenuItem *>();
    }
    // In case we are updating a parent like LnF we refresh all defaults
    if (item->isCategoryOwner() && item->parent() != rootItem()) {
        refreshDefaults();
        return;
    }

    KCModuleData *moduleData = loadModuleData(item->metaData());
    if (moduleData) {
        connect(moduleData, &KCModuleData::loaded, this, [this, item, moduleData, categoryIdx]() {
            item->setDefaultIndicator(!moduleData->isDefaults());
            updateCategoryModel(categoryIdx);
            moduleData->deleteLater();
        });
    }
}

void SidebarMode::updateCategoryModel(const QModelIndex &categoryIdx)
{
    auto sourceIdx = d->categorizedModel->mapToSource(categoryIdx);
    Q_EMIT d->model->dataChanged(sourceIdx, sourceIdx);

    auto subCateogryIdx = d->subCategoryModel->index(d->activeSubCategoryRow, 0);
    auto subCategorySourceIdx = d->categorizedModel->mapToSource(d->subCategoryModel->mapToSource(subCateogryIdx));
    Q_EMIT d->model->dataChanged(subCategorySourceIdx, subCategorySourceIdx);
}

int SidebarMode::activeSearchRow() const
{
    return d->activeSearchRow;
}

int SidebarMode::activeCategoryRow() const
{
    return d->activeCategoryRow;
}

void SidebarMode::setHeaderHeight(qreal height)
{
    if (height == d->moduleView->headerHeight()) {
        return;
    }

    d->moduleView->setHeaderHeight(height);
    Q_EMIT headerHeightChanged();
}

qreal SidebarMode::headerHeight() const
{
    return d->moduleView->headerHeight();
}

qreal SidebarMode::devicePixelRatio() const
{
    return d->moduleView->window()->devicePixelRatio();
}

void SidebarMode::refreshDefaults()
{
    if (d->m_defaultsIndicatorsVisible) {
        for (int i = 0; i < d->flatModel->rowCount(); ++i) {
            QModelIndex idx = d->flatModel->index(i, 0);
            auto item = idx.data(MenuModel::MenuItemRole).value<MenuItem *>();
            if (item->menu()) {
                continue;
            }

            KCModuleData *moduleData = loadModuleData(item->metaData());
            if (moduleData) {
                connect(moduleData, &KCModuleData::loaded, this, [this, item, moduleData]() {
                    item->setDefaultIndicator(!moduleData->isDefaults());
                    updateModelMenuItem(item);
                    moduleData->deleteLater();
                });
            }
        }
    }
}

void SidebarMode::toggleDefaultsIndicatorsVisibility()
{
    d->m_defaultsIndicatorsVisible = !d->m_defaultsIndicatorsVisible;
    d->moduleView->moduleShowDefaultsIndicators(d->m_defaultsIndicatorsVisible);
    refreshDefaults();
    d->config.setHighlightNonDefaultSettings(d->m_defaultsIndicatorsVisible);
    Q_EMIT defaultsIndicatorsVisibleChanged();
}

void SidebarMode::toggleShowIrrelevantModules()
{
    const bool show = !d->categorizedModel->showIrrelevantModules();
    d->categorizedModel->setShowIrrelevantModules(show);
    d->searchModel->setShowIrrelevantModules(show);
}

void SidebarMode::updateModelMenuItem(MenuItem *item)
{
    auto itemIdx = d->model->indexForItem(item);
    Q_EMIT d->model->dataChanged(itemIdx, itemIdx);
    MenuItem *parent = item->parent();
    while (parent) {
        auto parentIdx = d->model->indexForItem(parent);
        if (parentIdx.isValid()) {
            Q_EMIT d->model->dataChanged(parentIdx, parentIdx);
            parent = parent->parent();
        } else {
            parent = nullptr;
        }
    }
}

int SidebarMode::width() const
{
    return d->mainWidget->width();
}

bool SidebarMode::actionMenuVisible() const
{
    return d->actionMenuVisible;
}

void SidebarMode::setActionMenuVisible(bool visible)
{
    if (d->actionMenuVisible == visible) {
        return;
    }
    d->actionMenuVisible = visible;
    Q_EMIT actionMenuVisibleChanged();
}

int SidebarMode::activeSubCategoryRow() const
{
    return d->activeSubCategoryRow;
}

bool SidebarMode::defaultsIndicatorsVisible() const
{
    return d->m_defaultsIndicatorsVisible;
}

void SidebarMode::initWidget()
{
    // Create the widgets
    // SidebarMode and ModuleView have the reference
    Q_ASSERT_X(d->engine.use_count() == 2, Q_FUNC_INFO, qUtf8Printable(QString::number(d->engine.use_count())));
    d->quickWidget = new QQuickWidget(d->engine.get(), d->mainWidget);
    d->quickWidget->quickWindow()->setTitle(i18n("Sidebar"));
    d->quickWidget->setResizeMode(QQuickWidget::SizeRootObjectToView);

    d->quickWidget->rootContext()->setContextProperty(QStringLiteral("systemsettings"), this);

    d->quickWidget->rootContext()->setContextObject(new KLocalizedQmlContext(d->quickWidget));

    // Breaking change in Qt6: https://github.com/qt/qtdeclarative/commit/0d80dbd8c2cfc2a7d2a4d970b7acfc7fb5fb97a0
    // Use setContent to prevent the root item from being destroyed: https://github.com/qt/qtdeclarative/commit/69d61fecf2deee7510f5f2448614174683744d82
    QQmlComponent component(d->quickWidget->engine(),
                            QUrl(QStringLiteral("qrc:/qt/qml/org/kde/systemsettings/Main.qml")),
                            QQmlComponent::PreferSynchronous,
                            this);
    QQuickItem *item = qobject_cast<QQuickItem *>(component.create(d->quickWidget->rootContext()));
    if (!item) {
        for (const QList<QQmlError> errors = component.errors(); const auto &err : errors) {
            qWarning() << err.toString();
        }
        qFatal("Fatal error while loading the sidebar view qml component");
    }
    const int rootImplicitWidth = item->implicitWidth();
    if (rootImplicitWidth != 0) {
        d->quickWidget->setFixedWidth(rootImplicitWidth);
    } else {
        d->quickWidget->setFixedWidth(240);
    }

    setHeaderHeight(item->property("headerHeight").toReal());

    d->quickWidget->setContent(QUrl(), nullptr, item);
    connect(item, &QQuickItem::implicitWidthChanged, this, [this]() {
        const int rootImplicitWidth = d->quickWidget->rootObject()->property("implicitWidth").toInt();
        if (rootImplicitWidth != 0) {
            d->quickWidget->setFixedWidth(rootImplicitWidth);
        } else {
            d->quickWidget->setFixedWidth(240);
        }
    });

    // Settings NG: a theme can set the sidebar's content in from the top (Breeze NG's panels in relief do, by 6 px). The
    // page beside it comes down by as much, or the line under its title and the one under the search are not one line
    const auto levelPage = [this, item] {
        d->moduleView->setTopInset(qMax(0, qRound(item->y())));
    };
    connect(item, &QQuickItem::yChanged, d->moduleView, levelPage);
    levelPage();

    d->quickWidget->installEventFilter(this);

    d->mainLayout->addWidget(d->quickWidget);
    d->moduleView->hide();
    d->mainLayout->addWidget(d->moduleView);

    if (!startupModule().isEmpty()) {
        initPlaceHolderWidget();
        d->placeHolderWidget->show();
        MenuItem *item = rootItem()->descendantForModule(startupModule());
        if (item) {
            loadModule(d->model->indexForItem(item), startupModuleArgs());
        }
    } else if (homeItem()) {
        d->moduleView->show();
        QModelIndex index = d->categorizedModel->mapFromSource(d->model->indexForItem(homeItem()));
        if (index.isValid()) {
            loadModule(index);
        } else {
            d->moduleView->loadModule(d->model->indexForItem(homeItem()), QStringList());
            d->shown = d->moduleView->activeModuleMetadata().pluginId();
        }
    } else {
        initPlaceHolderWidget();
        d->placeHolderWidget->show();
    }
}

void SidebarMode::initPlaceHolderWidget()
{
    d->placeHolderWidget = new QQuickWidget(d->engine.get(), d->mainWidget);
    d->placeHolderWidget->quickWindow()->setTitle(i18n("Most Used"));
    d->placeHolderWidget->setResizeMode(QQuickWidget::SizeRootObjectToView);
    d->placeHolderWidget->engine()->rootContext()->setContextObject(new KLocalizedQmlContext(d->placeHolderWidget));
    d->placeHolderWidget->engine()->rootContext()->setContextProperty(QStringLiteral("systemsettings"), this);
    d->placeHolderWidget->setSource(QUrl(QStringLiteral("qrc:/qt/qml/org/kde/systemsettings/IntroPage.qml")));
    d->placeHolderWidget->installEventFilter(this);

    d->mainLayout->addWidget(d->placeHolderWidget);
}

void SidebarMode::reloadStartupModule()
{
    if (!startupModule().isEmpty()) {
        MenuItem *item = rootItem()->descendantForModule(startupModule());
        if (item) {
            loadModule(d->model->indexForItem(item), startupModuleArgs());
        }
    }
}

bool SidebarMode::eventFilter(QObject *watched, QEvent *event)
{
    if (watched != d->quickWidget && watched != d->mainWidget) {
        return QObject::eventFilter(watched, event);
    }

    // FIXME: those are all workarounds around the QQuickWidget brokenness
    switch (event->type()) {
    case QEvent::KeyPress: {
        // allow tab navigation inside the qquickwidget
        auto ke = static_cast<QKeyEvent *>(event);
        auto qqw = qobject_cast<QQuickWidget *>(watched);
        // Do nothing if qqw is nullptr, otherwise this would crash
        // This can happen if user has pressed ALT or other modifier key
        // to enable the quick shortcuts and there is a Widget on the same page.
        // BUG: 480006
        if (qqw == nullptr) {
            return false;
        }
        if (ke->key() == Qt::Key_Tab || ke->key() == Qt::Key_Backtab) {
            QCoreApplication::sendEvent(qqw->quickWindow(), event);
            return true;
        }
        break;
    }

    case QEvent::Leave: {
        if (watched == d->quickWidget) {
            QCoreApplication::sendEvent(d->quickWidget->quickWindow(), event);
        }
        break;
    }

    case QEvent::Resize: {
        if (watched == d->mainWidget) {
            Q_EMIT widthChanged();
        }
        break;
    }

    default:
        break;
    }

    return QObject::eventFilter(watched, event);
}

bool SidebarMode::advanced() const
{
    return KSharedConfig::openConfig()->group(QStringLiteral("NG")).readEntry("Advanced", false);
}

void SidebarMode::setAdvanced(bool advanced)
{
    if (advanced == this->advanced()) {
        return;
    }
    KConfigGroup group = KSharedConfig::openConfig()->group(QStringLiteral("NG"));
    group.writeEntry("Advanced", advanced);
    group.sync();
    Q_EMIT advancedChanged();
}

bool SidebarMode::canGoBack() const
{
    // (the page that is seen is one to go back to as soon as another is on its way: the button comes with the click, not
    // later with the page)
    return !d->history.isEmpty() || (d->turn && !d->turn->awaited().isEmpty() && !d->shown.isEmpty() && d->turn->awaited() != d->shown && d->takenBack.isEmpty());
}

void SidebarMode::goBack()
{
    // (another page was asked for, and is not begun: one goes back to the one that is still there)
    if (!d->turn->awaited().isEmpty() && !d->turn->begun() && d->takenBack.isEmpty()) {
        if (MenuItem *item = rootItem()->descendantForModule(d->moduleView->activeModuleMetadata().pluginId())) {
            turnTo(d->model->indexForItem(item), {}, true);
            return;
        }
    }
    while (!d->history.isEmpty()) {
        const QString id = d->history.constLast();
        MenuItem *item = rootItem()->descendantForModule(id);
        if (item) {
            // (one stays, for the changes not applied: the way back stays too)
            if (turnTo(d->model->indexForItem(item), {}, true)) {
                d->history.removeLast();
                if (d->turn->awaited() == id && !d->turn->begun()) {
                    d->takenBack.append(id);
                }
            }
            break;
        }
        d->history.removeLast();
    }
    Q_EMIT canGoBackChanged();
}

void SidebarMode::giveFocus()
{
    d->quickWidget->setFocus();
}

MenuItem *SidebarMode::rootItem() const
{
    return d->rootItem;
}

MenuItem *SidebarMode::homeItem() const
{
    return d->homeItem;
}

void SidebarMode::setStartupModule(const QString &startupModule)
{
    d->startupModule = startupModule;
}

QString SidebarMode::startupModule() const
{
    return d->startupModule;
}

void SidebarMode::setStartupModuleArgs(const QStringList &startupModuleArgs)
{
    d->startupModuleArgs = startupModuleArgs;
}

QStringList SidebarMode::startupModuleArgs() const
{
    return d->startupModuleArgs;
}

void SidebarMode::retranslateQml()
{
    d->engine->retranslate();
}

#include "moc_SidebarMode.cpp"
