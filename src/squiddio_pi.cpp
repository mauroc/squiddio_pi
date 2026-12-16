/******************************************************************************
 * Project:  OpenCPN
 * Purpose:  Squiddio plugin
 *
 ***************************************************************************
 *   Copyright (C) 2020 by Mauro Calvi                                     *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, write to the                         *
 *   Free Software Foundation, Inc.,                                       *
 *   51 Franklin Street, Fifth Floor, Boston, MA 02110-1301,  USA.         *
 ***************************************************************************
 */

#include "wx/wxprec.h"

#ifndef  WX_PRECOMP
#include "wx/wx.h"
#endif //precompiled headers

#include "squiddio_pi.h"
#include "logs.h"
#include <wx/fileconf.h>
#include <wx/fontdlg.h>
#include "sJSON.h"
#include "version.h"

#include "wx/jsonwriter.h"
#include "pugixml.hpp"

WX_DEFINE_LIST (LayerList);
WX_DEFINE_LIST (HyperlinkList);
WX_DEFINE_LIST (Plugin_HyperlinkList);

// the class factories, used to create and destroy instances of the PlugIn
//

// these variables are shared with NavObjectCollection
PoiMan *pPoiMan;
class logsWindow;


sJSON   *g_psJSON;
wxString                g_ReceivedODAPIMessage;
wxJSONValue             g_ReceivedODAPIJSONMsg;
wxString                g_ReceivedJSONMessage;
wxJSONValue             g_ReceivedJSONJSONMsg;
double                  g_dVar;
bool                    g_bODAvailable;
squiddio_pi             *g_squiddio_pi;



extern "C" DECL_EXP opencpn_plugin* create_pi(void *ppimgr) {
    return new squiddio_pi(ppimgr);
}

extern "C" DECL_EXP void destroy_pi(opencpn_plugin* p) {
    delete p;
}

//---------------------------------------------------------------------------------------------------------
//
//          PlugIn initialization and de-init
//
//---------------------------------------------------------------------------------------------------------

int period_secs(int period) {
    switch (period) {
    case 0: return 0;
    case 1: return 86400;
    case 2: return 43200;
    case 3: return 3600;
    case 4: return 1800;
    case 5: return 60;
    case 6: return 30;
    case 7: return 10;
    default: break;
    }
    return 0;
}

BEGIN_EVENT_TABLE( squiddio_pi, wxEvtHandler )
    EVT_MYEVENT( squiddio_pi::OnThreadActionFinished )
END_EVENT_TABLE()

squiddio_pi::squiddio_pi(void *ppimgr) :
        opencpn_plugin_118(ppimgr) // constructor initialization
{
    // Create the PlugIn icons
    initialize_images();
	
// Create the PlugIn icons  -from shipdriver
// loads png file for the listing panel icon
    wxFileName fn;
    auto path = GetPluginDataDir("squiddio_pi");
    fn.SetPath(path);
    fn.AppendDir("data");
    fn.SetFullName("poi_panel.png");

    path = fn.GetFullPath();

    wxInitAllImageHandlers();

    wxLogDebug(wxString("Using icon path: ") + path);
    if (!wxImage::CanRead(path)) {
        wxLogDebug("Initiating image handlers.");
        wxInitAllImageHandlers();
    }
    wxImage panelIcon(path);
    if (panelIcon.IsOk())
        m_panelBitmap = wxBitmap(panelIcon);
    else
        wxLogWarning("Squiddio panel icon has NOT been loaded");
// End of from Shipdriver	
	
	
    SetThreadRunning(false);
    m_vp = NULL;
    m_bDownloadCancelled = false;
    local_sq_layer = NULL;
    g_LastLogSent = 0;
    g_LastLogsRcvd = 0;
    m_bWaypointsReady = false;
    m_iStartTicks = 0;
    m_StartTimer.Bind(wxEVT_TIMER, &squiddio_pi::OnStartTimer, this);
    g_squiddio_pi = this;
    g_bODAvailable = false;
}

squiddio_pi::~squiddio_pi(void) {
    delete _img_marina_grn;
    delete _img_anchor_blu;
    delete _img_aton_gry;
    delete _img_aton_ora;
    delete _img_aton_yel;
    delete _img_club_pur;
    delete _img_fuelpump_red;
    delete _img_pier_yel;
    delete _img_ramp_azu;
    delete _img_ramp_grn;
    delete _img_generic_grn;
    delete _img_moorings_blu;
    
    delete _img_logimg_N;
    delete _img_logimg_NE;
    delete _img_logimg_E;
    delete _img_logimg_SE;
    delete _img_logimg_S;
    delete _img_logimg_SW;
    delete _img_logimg_W;
    delete _img_logimg_NW;
    delete _img_logimg_C;
    delete _img_logimg_U;

}

int squiddio_pi::Init(void) {

    wxLogMessage(_T("squiddio_pi: Init( )"));

    AddLocaleCatalog( _T("opencpn-squiddio_pi") );

    m_plogs_window = NULL;
    local_sq_layer = NULL;
    m_bWaypointsReady = false;
    m_iStartTicks = 0;
    g_PostPeriod = 0;
    g_RetrievePeriod = 0;
    g_LayerIdx = 0;
    g_OCPN = true;
    m_bDoneODVersionCall = false;
    m_bDoneODAPIVersionCall = false;
    m_bODAPIOK = false;
    m_iODAPIVersionMajor = 0;
    m_iODVersionMinor = 0;
    m_iODVersionPatch = 0;
    m_bODAPIMessageShown = false;
    m_bODFindPointInAnyBoundary = false;
    m_bODFindClosestBoundaryLineCrossing = false;
    m_bODFindFirstBoundaryLineCrossing = false;
    m_bODCreateBoundary = false;
    m_bODCreateBoundaryPoint = false;
    m_bODCreateTextPoint = false;
    m_bODDeleteTextPoint = false;
    m_bODAddPointIcon = false;
    m_bODDeletePointIcon = false;
    m_pOD_FindPointInAnyBoundary = NULL;
    m_pODFindClosestBoundaryLineCrossing = NULL;
    m_pODFindFirstBoundaryLineCrossing = NULL;
    m_pODFindFirstBoundaryLineCrossing = NULL;
    m_pODCreateBoundary = NULL;
    m_pODCreateBoundaryPoint = NULL;
    m_pODCreateTextPoint = NULL;
    m_pODDeleteTextPoint = NULL;
    m_pODAddPointIcon = NULL;
    m_pODDeletePointIcon = NULL;
    g_UrlVersion =  wxString::Format(wxT("%i"),PLUGIN_VERSION_MAJOR) + wxString::Format(wxT("%i"),PLUGIN_VERSION_MINOR);
    
    AddLocaleCatalog( _T("opencpn-squiddio_pi") );
    wxLogMessage(_T("Adding locale catalog: opencpn-squiddio_pi"));

    // Get a pointer to the opencpn display canvas, to use as a parent for windows created
    m_parent_window = GetOCPNCanvasWindow();

    wxMenu dummy_menu;

    wxMenuItem *pmi = new wxMenuItem(&dummy_menu, -1,
            _("sQuiddio: Show local POIs"));
    m_show_id = AddCanvasContextMenuItem(pmi, this);
    SetCanvasContextMenuItemViz(m_show_id, false);

    wxMenuItem *pmih = new wxMenuItem(&dummy_menu, -1,
            _("sQuiddio: Hide local POIs"));
    m_hide_id = AddCanvasContextMenuItem(pmih, this);
    SetCanvasContextMenuItemViz(m_hide_id, false);

    wxMenuItem *dnld = new wxMenuItem(&dummy_menu, -1,
            _("sQuiddio: Download local Points of Interest"));
    m_retrieve_id = AddCanvasContextMenuItem(dnld, this);
    SetCanvasContextMenuItemViz(m_retrieve_id, true);

    wxMenuItem *updi = new wxMenuItem(&dummy_menu, -1,
            _("sQuiddio: Update local Points of Interest"));
    m_update_id = AddCanvasContextMenuItem(updi, this);
    SetCanvasContextMenuItemViz(m_update_id, true);

    wxMenuItem *repi = new wxMenuItem(&dummy_menu, -1,
            _("sQuiddio: Report a POI at this location"));
    m_report_id = AddCanvasContextMenuItem(repi, this);
    SetCanvasContextMenuItemViz(m_report_id, true);
    
    wxMenuItem *repd = new wxMenuItem(&dummy_menu, -1,
            _("sQuiddio: Download satellite images for POIs"));
    m_download_id = AddCanvasContextMenuItem(repd, this);
    SetCanvasContextMenuItemViz(m_download_id, true);
    

    pLayerList = new LayerList;
    pPoiMan = new PoiMan;
    link = new Plugin_Hyperlink;

    m_pconfig = GetOCPNConfigObject();
    LoadConfig();
    g_BaseChartDir =  (g_BaseChartDir == wxEmptyString) ? g_InitChartDir : g_BaseChartDir;
    g_ZoomLevels = (g_ZoomLevels == wxEmptyString) ? _T("15,17") : g_ZoomLevels;

    if(!m_bDoneODAPIVersionCall) GetODAPI();
    
    wxString base_dir = *GetpPrivateApplicationDataLocation()+wxFileName::GetPathSeparator();
    layerdir = base_dir + _T("plugins") + wxFileName::GetPathSeparator()+ _T("squiddio");

    if (!wxDir::Exists(base_dir + _T("plugins")))
        wxFileName::Mkdir(base_dir + _T("plugins"));

    if (!wxDir::Exists(layerdir)) {
        wxFileName::Mkdir(layerdir);
        wxString old_dir = base_dir + _T("squiddio");
        if (wxDir::Exists(old_dir))
            MoveDataDir(old_dir, layerdir);
    }

    if (wxDir::Exists(layerdir)) {
        wxString laymsg;
        laymsg.Printf(wxT("squiddio_pi: getting .gpx layer files from: %s"), layerdir.c_str());
//         wxLogMessage(laymsg);
//         wxLogMessage(wxString::Format(_T("squiddio_pi: getting .gpx layer files from: %s")), layerdir.c_str() );

        LoadLayers(layerdir);   // shown by StartWaypoints()
    }

    //    This PlugIn needs a toolbar icon, so request its insertion
	
#ifdef PLUGIN_USE_SVG
      m_leftclick_tool_id = InsertPlugInToolSVG( _T( "Squiddio" ),
	  _svg_squiddio, _svg_squiddio, _svg_squiddio_toggled, 
	  wxITEM_CHECK, _("Squiddio"), _T( "") , NULL, 
	  SQUIDDIO_TOOL_POSITION, 0, this);
#else
    m_leftclick_tool_id = InsertPlugInTool(_T(""), _img_plugin_logo,
            _img_plugin_logo, wxITEM_CHECK, _("sQuiddio"), _T(""), NULL,
            SQUIDDIO_TOOL_POSITION, 0, this);
#endif
 
    m_pThread = new SquiddioThread(this);
    wxThreadError err = m_pThread->Run();

    if ( err != wxTHREAD_NO_ERROR )
    {
        delete m_pThread;
        m_pThread = NULL;
    }

    return (
    WANTS_OVERLAY_CALLBACK |
    WANTS_OPENGL_OVERLAY_CALLBACK |
    INSTALLS_CONTEXTMENU_ITEMS |
    WANTS_CURSOR_LATLON |
    WANTS_NMEA_SENTENCES |
    WANTS_PREFERENCES |
    USES_AUI_MANAGER |
    WANTS_CONFIG |
    WANTS_TOOLBAR_CALLBACK |
    INSTALLS_TOOLBAR_TOOL |
    WANTS_PLUGIN_MESSAGING    |
    WANTS_LATE_INIT
    );
}

bool squiddio_pi::DeInit(void) {
    m_StartTimer.Stop();
    RenderLayers(true);
    
    RemovePlugInTool(m_leftclick_tool_id);

    if (m_plogs_window) {
        m_AUImgr->DetachPane(m_plogs_window);
        m_plogs_window->Close();
    }

    RemoveCanvasContextMenuItem(m_show_id);
    RemoveCanvasContextMenuItem(m_hide_id);
    RemoveCanvasContextMenuItem(m_retrieve_id);
    RemoveCanvasContextMenuItem(m_update_id);
    RemoveCanvasContextMenuItem(m_report_id);
    RemoveCanvasContextMenuItem(m_download_id);

    PoiList::compatibility_iterator node = pPoiMan->GetWaypointList()->GetFirst();
    
    while (node) {
        Poi *rp = node->GetData();
        HidePOI(rp);
        node = node->GetNext();
    }
    
    LayerList::iterator it;
    int index = 0;
    for (it = (*pLayerList).begin(); it != (*pLayerList).end(); ++index) {
        Layer * l = (Layer *) (*it);
        ++it;
        pLayerList->DeleteObject(l);
        if (g_DelGpxs && !l->IsVisibleOnChart()) {
            wxRemoveFile(l->m_LayerFileName);
            if (g_InvisibleLayers.Contains(l->m_LayerName))
                g_InvisibleLayers.Replace(l->m_LayerName + _T(";"), wxEmptyString);
            wxLogMessage(_T("squiddio_pi: Deleting .gpx file (per user setting): ") + l->m_LayerFileName );
        }
        delete l;
    }
    SaveConfig();
    RequestRefresh(m_parent_window);
    
    {
        wxCriticalSectionLocker enter(m_pThreadCS);
        if (m_pThread) // does the thread still exist?
        {
            while (m_pThread->IsWorking())
            {
                wxMilliSleep(10);
            }
            if (m_pThread->Delete() != wxTHREAD_NO_ERROR )
                wxLogError(_T("Can't delete the thread!"));
        }
    } // exit from the critical section to give the thread
        // the possibility to enter its destructor
        // (which is guarded with m_pThreadCS critical section!)
    while (1)
    {
        { // was the ~MyThread() function executed?
            wxCriticalSectionLocker enter(m_pThreadCS);
            if (!m_pThread)
                break;
        }
        // wait for thread completion
    }
    
    //Last resort check for thread completion, wait if it looks bad
    #define THREAD_WAIT_SECONDS  5
    //  Try to wait a bit to see if all compression threads exit nicely
    wxDateTime now = wxDateTime::Now();
    time_t stall = now.GetTicks();
    time_t end = stall + THREAD_WAIT_SECONDS;
    
    while(IsThreadRunning() && stall < end ){
        wxDateTime later = wxDateTime::Now();
        stall = later.GetTicks();
        
        wxYield();
        wxSleep(1);
        if( !IsThreadRunning() )
            break;
    }

    delete pLayerList;
    delete pPoiMan;
    delete link;
    delete m_plogs_window;
    delete m_vp;
    m_vp = NULL;
    local_sq_layer = NULL;
    return true;
}
bool squiddio_pi::LoadConfig(void) {
    wxFileConfig *pConf = (wxFileConfig *) m_pconfig;

    if (!pConf)
        return false;

    pConf->SetPath ( _T ( "/Directories" ) );
    pConf->Read(_T("InitChartDir"), &g_InitChartDir);

    pConf->SetPath(_T("/PlugIns/libsquiddio_pi.so"));
//     pConf->Read(_T("VisibleSqLayers"), &g_VisibleLayers);
    pConf->Read(_T("InvisibleSqLayers"), &g_InvisibleLayers);
    pConf->Read(_T("PostPeriod"), &g_PostPeriod);
    pConf->Read(_T("RetrievePeriod"), &g_RetrievePeriod);
    pConf->Read(_T("LastLogSent"), &g_LastLogSent);
    pConf->Read(_T("LastLogsRcvd"), &g_LastLogsRcvd);
    pConf->Read(_T("Email"), &g_Email);
    pConf->Read(_T("ApiKey"), &g_ApiKey);
    pConf->Read(_T("OCPN"), &g_OCPN, true);
    pConf->Read(_T("DomainName"), &g_DomainName, _T("https://squidd.io"));
    // Older versions saved the unencrypted address; the API key is sent to it.
    if (g_DomainName == _T("http://squidd.io"))
        g_DomainName = _T("https://squidd.io");
    
    pConf->Read(_T("ViewMarinas"), &g_ViewMarinas, true);
    pConf->Read(_T("ViewAnchorages"), &g_ViewAnchorages, true);
    pConf->Read(_T("ViewDocks"), &g_ViewDocks, true);
    pConf->Read(_T("ViewYachtClubs"), &g_ViewYachtClubs, true);
    pConf->Read(_T("ViewMoorings"), &g_ViewMoorings, true);
    pConf->Read(_T("ViewFuelStations"), &g_ViewFuelStations, true);
    pConf->Read(_T("ViewBoatYards"), &g_ViewBoatYards, true);
    pConf->Read(_T("ViewRamps"), &g_ViewRamps, true);
    pConf->Read(_T("ViewAIS"), &g_ViewAIS, false);
    pConf->Read(_T("ViewNDBC"), &g_ViewNDBC, false);
    pConf->Read(_T("ViewShipRep"), &g_ViewShipRep, false);
    pConf->Read(_T("ViewOthers"), &g_ViewOthers, true);
    
    pConf->Read(_T("ChartDnldDir"), &g_BaseChartDir);
    pConf->Read(_T("ZoomLevels"), &g_ZoomLevels);
    pConf->Read(_T("DownloadVPMap"), &g_DownloadVPMap, false);
    pConf->Read(_T("DelGpxs"), &g_DelGpxs, false);
    pConf->Read(_T("SendNmea"), &g_SendNmea, false);
    pConf->Read(_T("NmeaDownSample"), &g_NmeaDownSample, 20);

    pConf->Read(_T("TextPointShowName"), &g_bODTextPointShowName, true);
    pConf->Read(_T("TextPosition"), &g_iODTextPointTextPosition, TEXT_BOTTOM);
    
    wxString  l_wxsDefautlTextColour;
    pConf->Read( wxS( "TextDefaultColour" ), &l_wxsDefautlTextColour, wxS( "BLACK" ) );
    g_colourODDefaultTextColour.Set( l_wxsDefautlTextColour );
    wxString  l_wxsDefautlTextBackgroundColour;
    pConf->Read( wxS( "TextDefaultBackgroundColour" ), &l_wxsDefautlTextBackgroundColour, wxS( "YELLOW" ) );
    g_colourODDefaultTextBackgroundColour.Set( l_wxsDefautlTextBackgroundColour );
    pConf->Read(_T("TextBackgroundTransparency"), &g_iODTextBackgroundTransparency, 100);
    int l_fontInfo;
    bool l_bfontInfo;
    wxFont *l_pDisplayTextFont = GetOCPNScaledFont_PlugIn( wxS("Marks"), 0 );
    pConf->Read( wxS( "DefaultTextPointPointSize" ), &l_fontInfo, (int)l_pDisplayTextFont->GetPointSize() );
    g_fontODDisplayTextFont.SetPointSize( l_fontInfo );
    pConf->Read( wxS( "DefaultTextPointFontFamily" ), &l_fontInfo, (int)l_pDisplayTextFont->GetFamily() );
    g_fontODDisplayTextFont.SetFamily( (wxFontFamily)l_fontInfo );
    pConf->Read( wxS( "DefaultTextPointFontStyle" ), &l_fontInfo, (int)l_pDisplayTextFont->GetStyle() );
    g_fontODDisplayTextFont.SetStyle( (wxFontStyle)l_fontInfo );
    pConf->Read( wxS( "DefaultTextPointFontWeight" ), &l_fontInfo, (int)l_pDisplayTextFont->GetWeight() );
    g_fontODDisplayTextFont.SetWeight( (wxFontWeight)l_fontInfo );
    pConf->Read( wxS( "DefaultTextPointFontUnderline" ), &l_bfontInfo, false );
    g_fontODDisplayTextFont.SetUnderlined( l_bfontInfo );
#if wxCHECK_VERSION(3,0,0)   
    pConf->Read( wxS( "DefaultTextPointFontStrikethrough" ), &l_bfontInfo, false );
    g_fontODDisplayTextFont.SetStrikethrough( l_bfontInfo );
#endif        
    wxString l_wxsFaceName;
    pConf->Read( wxS( "DefaultTextPointFaceName" ), &l_wxsFaceName, l_pDisplayTextFont->GetFaceName() );
    g_fontODDisplayTextFont.SetFaceName( l_wxsFaceName );
    pConf->Read( wxS( "DefaultTextPointFontEncoding" ), &l_fontInfo, (int)l_pDisplayTextFont->GetEncoding() );
    g_fontODDisplayTextFont.SetEncoding( (wxFontEncoding)l_fontInfo );
    pConf->Read( wxS( "DefaultTextPointDisplayTextWhen" ), &g_iTextPointDisplayTextWhen, TEXTPOINT_DISPLAY_TEXT_SHOW_ON_ROLLOVER );
    
    return true;
}

bool squiddio_pi::SaveConfig(void) {
    wxFileConfig *pConf = (wxFileConfig *) m_pconfig;

    if (!pConf)
        return false;

    pConf->SetPath(_T("/PlugIns/libsquiddio_pi.so"));
    pConf->Write(_T("InvisibleSqLayers"), g_InvisibleLayers);
    pConf->Write(_T("PostPeriod"), g_PostPeriod);
    pConf->Write(_T("RetrievePeriod"), g_RetrievePeriod);
    pConf->Write(_T("LastLogSent"), g_LastLogSent);
    pConf->Write(_T("LastLogsRcvd"), g_LastLogsRcvd);
    pConf->Write(_T("Email"), g_Email);
    pConf->Write(_T("ApiKey"), g_ApiKey);
    pConf->Write(_T("OCPN"), g_OCPN);
    pConf->Write(_T("DomainName"), g_DomainName);
    
    
    pConf->Write(_T("ViewMarinas"), g_ViewMarinas);
    pConf->Write(_T("ViewAnchorages"), g_ViewAnchorages);
    pConf->Write(_T("ViewDocks"), g_ViewDocks);
    pConf->Write(_T("ViewYachtClubs"), g_ViewYachtClubs);
    pConf->Write(_T("ViewMoorings"), g_ViewMoorings);
    pConf->Write(_T("ViewFuelStations"), g_ViewFuelStations);
    pConf->Write(_T("ViewBoatYards"), g_ViewBoatYards);
    pConf->Write(_T("ViewRamps"), g_ViewRamps);
    pConf->Write(_T("ViewAIS"), g_ViewAIS);
    pConf->Write(_T("ViewNDBC"), g_ViewNDBC);
    pConf->Write(_T("ViewShipRep"), g_ViewShipRep);
    pConf->Write(_T("ViewOthers"), g_ViewOthers);
    
    pConf->Write(_T("ChartDnldDir"), g_BaseChartDir);
    pConf->Write(_T("ZoomLevels"), g_ZoomLevels);
    pConf->Write(_T("DownloadVPMap"), g_DownloadVPMap);
    pConf->Write(_T("DelGpxs"), g_DelGpxs);
    pConf->Write(_T("SendNmea"), g_SendNmea);

    pConf->Write(_T("TextPointShowName"), g_bODTextPointShowName);
    pConf->Write(_T("TextPosition"), g_iODTextPointTextPosition);
    pConf->Write(_T("TextDefaultColour"), g_colourODDefaultTextColour.GetAsString( wxC2S_CSS_SYNTAX ));
    pConf->Write(_T("TextDefaultBackgroundColour"), g_colourODDefaultTextBackgroundColour.GetAsString( wxC2S_CSS_SYNTAX ));
    pConf->Write(_T("TextBackgroundTransparency"), g_iODTextBackgroundTransparency);
    pConf->Write(_T("DefaultTextPointPointSize"), g_fontODDisplayTextFont.GetPointSize() );
    pConf->Write(_T("DefaultTextPointFontFamily"), (int)g_fontODDisplayTextFont.GetFamily() );
    pConf->Write(_T("DefaultTextPointFontStyle"), (int)g_fontODDisplayTextFont.GetStyle() );
    pConf->Write(_T("DefaultTextPointFontWeight"), (int)g_fontODDisplayTextFont.GetWeight() );
    pConf->Write(_T("DefaultTextPointFontUnderline"), g_fontODDisplayTextFont.GetUnderlined() );
    pConf->Write(_T("DefaultTextPointFontUnderline"), g_fontODDisplayTextFont.GetUnderlined() );
#if wxCHECK_VERSION(3,0,0)        
    pConf->Write(_T("DefaultTextPointFontStrikethrough"), g_fontODDisplayTextFont.GetStrikethrough() );
#endif
    pConf->Write(_T("DefaultTextPointFaceName"), g_fontODDisplayTextFont.GetFaceName() );
    pConf->Write(_T("DefaultTextPointFontEncoding"), (int)g_fontODDisplayTextFont.GetEncoding() );
    pConf->Write(_T("DefaultTextPointDisplayTextWhen"), g_iTextPointDisplayTextWhen );
    
    
    return true;
}

bool squiddio_pi::LoadLayers(wxString &path) {
    wxArrayString file_array;
    wxDir dir;
    Layer *l;
    dir.Open(path);
    if (dir.IsOpened()) {
        wxString filename;
        bool cont = dir.GetFirst(&filename);
        while (cont) {
            file_array.Clear();
            filename.Prepend(wxFileName::GetPathSeparator());
            filename.Prepend(path);
            wxFileName f(filename);
            size_t nfiles = 0;
            if (f.GetExt().IsSameAs(wxT("gpx")))
                file_array.Add(filename); // single-gpx-file layer
            else {
                wxDir dir(filename);
                if (dir.IsOpened()) {
                    nfiles = dir.GetAllFiles(filename, &file_array,
                            wxT("*.gpx"));      // layers subdirectory set
                }
            }

            if (file_array.GetCount()) {
                l = new Layer();
                l->m_LayerID = ++g_LayerIdx;
                l->m_LayerFileName = file_array[0];

                if (file_array.GetCount() <= 1)
                    wxFileName::SplitPath(file_array[0], NULL, NULL, &(l->m_LayerName), NULL, NULL);
                else
                    wxFileName::SplitPath(filename, NULL, NULL, &(l->m_LayerName), NULL, NULL);

                bool bLayerViz = false;

                if ((!g_InvisibleLayers.Contains(l->m_LayerName)) || (l->m_LayerName.Contains(_T("logs")) && g_RetrievePeriod > 0))
                    bLayerViz = true;

                l->m_bIsVisibleOnChart = bLayerViz;

                wxString laymsg;
                laymsg.Printf(wxT("squiddio_pi: new layer %d: %s"), l->m_LayerID, l->m_LayerName.c_str());
                wxLogMessage(laymsg);

                pLayerList->Insert(l);

                //  Load the entire file array as a single layer
                for (unsigned int i = 0; i < file_array.GetCount(); i++) {
                    wxString file_path = file_array[i];
                    if (::wxFileExists(file_path)) {
                        LoadLayerItems(file_path, l, bLayerViz);
                    }
                }
            }
            cont = dir.GetNext(&filename);
        }
    }
    return true;

}

bool squiddio_pi::LoadLayerItems(wxString &file_path, Layer *l, bool show) {
    NavObjectCollection1 *pSet = new NavObjectCollection1;
    pSet->load_file(file_path.fn_str());
    long nItems = pSet->LoadAllGPXObjectsAsLayer(l->m_LayerID, show);

    l->m_NoOfItems += nItems;

//     wxString objmsg;
//     objmsg.Printf(wxT("squiddio_pi: loaded GPX file %s with %ld items."), file_path.c_str(), nItems);
//     wxLogMessage(objmsg);
    wxLogMessage(wxString::Format(_T("squiddio_pi: loaded GPX file %s with %ld items."), file_path.c_str(), nItems));
    delete pSet;
    return nItems > 0;
}

Layer * squiddio_pi::LoadLayer(wxString file_path, wxString region) {
    Layer * l = new Layer();
    if (::wxFileExists(file_path)) {

        l->m_LayerID = ++g_LayerIdx;
        if (file_path.Contains(_T("logs.gpx"))) {
            l->m_LayerName = _T("logs");
        } else {
            l->m_LayerName = _T("SQ_") + region;
        }
        l->m_LayerFileName = file_path;
        l->m_bIsVisibleOnChart = true;
        pLayerList->Insert(l);

        LoadLayerItems(file_path, l, true);
    }
    return l;
}

bool squiddio_pi::ShowType(Poi * wp) {
    if (wp->m_IconName == _T("marina_grn"))
        return g_ViewMarinas;
    else if (wp->m_IconName == _T("anchor_blu"))
        return g_ViewAnchorages;
    else if (wp->m_IconName == _T("pier_yel"))
        return g_ViewDocks;
    else if (wp->m_IconName == _T("club_pur"))
        return g_ViewYachtClubs;
    else if (wp->m_IconName == _T("moorings_blu"))
        return g_ViewMoorings;
    else if (wp->m_IconName == _T("fuelpump_red"))
        return g_ViewFuelStations;
    else if (wp->m_IconName == _T("ramp_grn"))
        return g_ViewBoatYards;
    else if (wp->m_IconName == _T("ramp_azu"))
        return g_ViewRamps;
    else if (wp->m_IconName == _T("aton_gry"))
        return g_ViewAIS;
    else if (wp->m_IconName == _T("aton_ora"))
        return g_ViewNDBC;
    else if (wp->m_IconName == _T("aton_yel")) {
        // do not show ship reports that are 'expired' (i.e.  the .gpx file is older than 12 hours ago)
        if (wp->GetCreateTime().IsLaterThan( wxDateTime::Now() - wxTimeSpan::Hours(12)))
            return g_ViewShipRep;
        else
            return false;
    }
    else if (wp->m_IconName == _T("generic_grn"))
        return g_ViewOthers;
    else
        return true;
}

void squiddio_pi::RenderLayers(bool hidePOI) {
    Layer * l;
    LayerList::iterator it;
    int index = 0;
    for (it = (*pLayerList).begin(); it != (*pLayerList).end(); ++it, ++index) {
        l = (Layer *) (*it);
        l->SetVisibleNames(false);
        RenderLayerContentsOnChart(l, false, hidePOI);
    }
}

void squiddio_pi::RenderLayerContentsOnChart(Layer *layer, bool save_config, bool hidePOI) {

    // Ask OCPN_Draw once per layer, not for every POI, and only if it is in use
    if (m_bWaypointsReady && !g_OCPN && !m_bDoneODAPIVersionCall) {
        GetODAPI();
        AddODIcons();
    }

    // Process POIs in this layer

    PoiList::compatibility_iterator node = pPoiMan->GetWaypointList()->GetFirst();

    while (node) {
        Poi *rp = node->GetData();
        if (rp && (rp->m_LayerID == layer->m_LayerID)) {
            rp->SetVisible(layer->IsVisibleOnChart());
            rp->SetNameShown(false);
            if (layer->IsVisibleOnChart() && ShowType(rp) && !hidePOI )
                ShowPOI(rp);
            else
                HidePOI(rp);
        }
        node = node->GetNext();
    }

    if (layer->IsVisibleOnChart()) {
        if (g_InvisibleLayers.Contains(layer->m_LayerName))
            g_InvisibleLayers.Replace(layer->m_LayerName + _T(";"), wxEmptyString);
    } else {
        if (!g_InvisibleLayers.Contains(layer->m_LayerName))
            g_InvisibleLayers.Append(layer->m_LayerName + _T(";"));
    }
    RequestRefresh(m_parent_window);
    if (save_config)
        SaveConfig();
}
bool squiddio_pi::ShowPOI(Poi * wp) {
    if (!m_bWaypointsReady) return false;

    double lat = wp->m_lat;
    double lon = wp->m_lon;
    wxString name = wp->GetName();
    wxString m_GUID = wp->m_GUID;
    wxString m_iconname = wp->m_IconName;
    
    if(g_OCPN) {
        PlugIn_Waypoint * pPoint = new PlugIn_Waypoint(lat, lon, m_iconname, name,
                m_GUID);
        pPoint->m_HyperlinkList = new Plugin_HyperlinkList;
        pPoint->m_MarkDescription = wp->m_MarkDescription;

        int NbrOfLinks = wp->m_HyperlinkList->GetCount();

        if( NbrOfLinks > 0 ) {
            HyperlinkList::compatibility_iterator linknode = wp->m_HyperlinkList->GetFirst();
            while( linknode ) {
                wp_link = linknode->GetData();
                Plugin_Hyperlink *sq_link = new Plugin_Hyperlink;
                sq_link->Link = wp_link->Link;
                sq_link->DescrText = wp_link->DescrText;
                sq_link->Type = wxEmptyString;
                pPoint->m_HyperlinkList->Append(sq_link);
                linknode = linknode->GetNext();
            }
        }

        bool added = AddSingleWaypoint(pPoint, false);
        // OpenCPN made its own copy
        pPoint->m_HyperlinkList->DeleteContents(true);
        delete pPoint->m_HyperlinkList;
        pPoint->m_HyperlinkList = NULL;
        delete pPoint;
        return added;
    } else {
        CreateTextPoint_t *pCTP = new CreateTextPoint_t;
        pCTP->name = wp->GetName();
        pCTP->iconname = wp->m_IconName;
        pCTP->ShowName = g_bODTextPointShowName;
        pCTP->lat = wp->m_lat;
        pCTP->lon = wp->m_lon;
        pCTP->GUID = wp->m_GUID;
        pCTP->description =  wp->m_MarkDescription;
        pCTP->TextToDisplay = ((g_bODTextPointShowName) ? _T("") : (wp->GetName() + _T("\n")) ) + wp->m_MarkDescription;
        pCTP->TextFont = g_fontODDisplayTextFont;
        pCTP->TextColour = g_colourODDefaultTextColour.GetAsString();
        pCTP->TextPointDisplayTextWhen = g_iTextPointDisplayTextWhen;
        pCTP->TextPosition = g_iODTextPointTextPosition;
        pCTP->BackgroundColour = g_colourODDefaultTextBackgroundColour.GetAsString();
        pCTP->BackgroundTransparancy = g_iODTextBackgroundTransparency;
        pCTP->ringscolour = _T("DEFAULT");
        pCTP->ringsvisible = false;
        pCTP->ringsnumber = 0;
        pCTP->defaultFont = false;
        pCTP->Visible = true;
        pCTP->temporary = true;
        
        pCTP->TextPointHyperLinkList.clear();

        int NbrOfLinks = wp->m_HyperlinkList->GetCount();
        if( NbrOfLinks > 0 ) {
            HyperlinkList::compatibility_iterator linknode = wp->m_HyperlinkList->GetFirst();
            while( linknode ) {
                HyperLinkList_t *l_list = new HyperLinkList_t;
                wp_link = linknode->GetData();
                l_list->sLink = wp_link->Link;
                l_list->sDescription = wp_link->DescrText;
                pCTP->TextPointHyperLinkList.insert(pCTP->TextPointHyperLinkList.end(), l_list);
                linknode = linknode->GetNext();
            }
        }

        bool added = false;
        
        if(m_bODCreateTextPoint) added = (*m_pODCreateTextPoint)(pCTP);

        return added;
    }
}

bool squiddio_pi::HidePOI(Poi * wp) {
    if (!m_bWaypointsReady) return false;

    if(g_OCPN)
        return DeleteSingleWaypoint(wp->m_GUID);
    else {
        DeleteTextPoint_t * pDTP = new DeleteTextPoint_t;
        pDTP->GUID = wp->m_GUID;
        bool deleted = false;
        if(m_pODDeleteTextPoint && g_bODAvailable)
            deleted = (*m_pODDeleteTextPoint)(pDTP);
        return deleted;
    }
        
}

void squiddio_pi::UpdateAuiStatus(void) {
    //    This method is called after the PlugIn is initialized
    //    and the frame has done its initial layout, possibly from a saved wxAuiManager "Perspective"
    //    It is a chance for the PlugIn to syncronize itself internally with the state of any Panes that
    //    were added to the frame in the PlugIn ctor.

    //    We use this callback here to keep the context menu selection in sync with the window state
    //SetCanvasContextMenuItemViz(m_hide_id, false);
    //SetCanvasContextMenuItemViz(m_show_id, false);
}
// OpenCPN's waypoint manager does not exist yet in Init(), nor in LateInit() in
// kiosk mode. Waypoint and icon calls made before then crash OpenCPN 5.14.0 and
// are silently ignored by later versions, so nothing is shown until this has run.
// Returns false if it is still too early.
bool squiddio_pi::StartWaypoints() {
    if (m_bWaypointsReady) return true;

    if (!AddCustomWaypointIcon(_img_marina_grn, _T("marina_grn"), _T("Marina")))
        return false;
    AddCustomWaypointIcon(_img_anchor_blu, _T("anchor_blu"), _T("Anchorage"));
    AddCustomWaypointIcon(_img_aton_gry, _T("aton_gry"), _T("AIS ATON Marker"));
    AddCustomWaypointIcon(_img_aton_ora, _T("aton_ora"), _T("NDBC Buoy"));
    AddCustomWaypointIcon(_img_aton_yel, _T("aton_yel"), _T("NDBC Ship"));
    AddCustomWaypointIcon(_img_club_pur, _T("club_pur"), _T("Yacht Club"));
    AddCustomWaypointIcon(_img_fuelpump_red, _T("fuelpump_red"), _T("Fuel Station"));
    AddCustomWaypointIcon(_img_pier_yel, _T("pier_yel"), _T("Dock/Pier"));
    AddCustomWaypointIcon(_img_ramp_azu, _T("ramp_azu"), _T("Boat Ramp"));
    AddCustomWaypointIcon(_img_ramp_grn, _T("ramp_grn"), _T("Boat Yard"));
    AddCustomWaypointIcon(_img_moorings_blu, _T("moorings_blu"), _T("Moorings Buoys"));
    AddCustomWaypointIcon(_img_generic_grn, _T("generic_grn"), _T("Generic POI"));

    AddCustomWaypointIcon(_img_logimg_N, _T("logimg_N"), _T("North"));
    AddCustomWaypointIcon(_img_logimg_NE, _T("logimg_NE"), _T("North East"));
    AddCustomWaypointIcon(_img_logimg_E, _T("logimg_E"), _T("East"));
    AddCustomWaypointIcon(_img_logimg_SE, _T("logimg_SE"), _T("South East"));
    AddCustomWaypointIcon(_img_logimg_S, _T("logimg_S"), _T("South"));
    AddCustomWaypointIcon(_img_logimg_SW, _T("logimg_SW"), _T("South West"));
    AddCustomWaypointIcon(_img_logimg_W, _T("logimg_W"), _T("West"));
    AddCustomWaypointIcon(_img_logimg_NW, _T("logimg_NW"), _T("North West"));
    AddCustomWaypointIcon(_img_logimg_C, _T("logimg_C"), _T("Checked in"));
    AddCustomWaypointIcon(_img_logimg_U, _T("logimg_U"), _T("Unknown heading"));

    m_bWaypointsReady = true;
    RenderLayers();
    return true;
}

void squiddio_pi::OnStartTimer(wxTimerEvent& event) {
    // Kiosk mode only. Any waypoint in the list proves that the manager exists.
    // If the user has none, allow OpenCPN 10 s to finish once its window is shown.
    wxWindow *frame = wxGetTopLevelParent(m_parent_window);
    if (frame && frame->IsShown()) m_iStartTicks++;
    if (GetWaypointGUIDArray().GetCount() == 0 && m_iStartTicks < 20) return;
    if (StartWaypoints()) m_StartTimer.Stop();
}

void squiddio_pi::LateInit(void){
    // In kiosk mode this is called before OpenCPN's window is shown
    wxWindow *frame = wxGetTopLevelParent(m_parent_window);
    if (!frame || !frame->IsShown() || !StartWaypoints())
        m_StartTimer.Start(500);

    SetCanvasContextMenuItemViz(m_hide_id, false);
    SetCanvasContextMenuItemViz(m_show_id, false);
            
    SetLogsWindow();
    
}
void squiddio_pi::SetCursorLatLon(double lat, double lon) {
    m_cursor_lon = lon;
    m_cursor_lat = lat;

    int lat_sector = abs((int)m_cursor_lat / 5);
    int lon_sector = abs((int)m_cursor_lon / 5);
    wxString lat_quadrant = (m_cursor_lat > 0) ? (_T("N")) : (_T("S"));
    wxString lon_quadrant = (m_cursor_lon > 0) ? (_T("E")) : (_T("W"));
    local_region = lat_quadrant << wxString::Format(wxT("%02i"), lat_sector)
            << lon_quadrant << wxString::Format(wxT("%02i"), lon_sector);

    local_sq_layer = GetLocalLayer();
    if (local_sq_layer != NULL) {
        SetCanvasContextMenuItemViz(m_hide_id, local_sq_layer->IsVisibleOnChart());
        SetCanvasContextMenuItemViz(m_show_id, !local_sq_layer->IsVisibleOnChart());
        SetCanvasContextMenuItemViz(m_retrieve_id, false);
        SetCanvasContextMenuItemViz(m_update_id, true);
    } else {
        SetCanvasContextMenuItemViz(m_hide_id, false);
        SetCanvasContextMenuItemViz(m_show_id, false);
        SetCanvasContextMenuItemViz(m_retrieve_id, true);
        SetCanvasContextMenuItemViz(m_update_id, false);
    }
}

void squiddio_pi::SwitchPointType(bool bPointType, bool Changed) {
    if(g_OCPN == bPointType && Changed) {
        RenderLayers(true);
        RenderLayers();
    } else if(g_OCPN != bPointType) {
        if(bPointType == OCPN_WAYPOINTS)
            wxLogMessage(_T("squiddio_pi: Switch from OCPN Waypoints to ODText Points"));
        else
            wxLogMessage(_T("squiddio_pi: Switch from ODText Points to OCPN Waypoints"));
        RenderLayers(true);
        g_OCPN = bPointType;
        RenderLayers();
    }
}

void squiddio_pi::OnContextMenuItemCallback(int id) {
        
    if (id == m_show_id || id == m_hide_id) {
        if (local_sq_layer == NULL) return;
        local_sq_layer->SetVisibleOnChart(!local_sq_layer->IsVisibleOnChart());
        RenderLayerContentsOnChart(local_sq_layer, true);
        wxLogMessage(_T("squiddio_pi: toggled layer: ") + local_sq_layer->m_LayerName);
    } else if (id == m_retrieve_id || id == m_update_id) {
        m_rgn_to_dld = local_region;
        RefreshLayer();
    } else if (id == m_report_id) {
        wxString url_path = g_DomainName +_T("/locations/new?lat=");
        url_path.Append(
                wxString::Format(wxT("%f"), m_cursor_lat) << _T("&lon=")
                        << wxString::Format(wxT("%f"), m_cursor_lon));
        if (!CheckIsOnline() || !wxLaunchDefaultBrowser(url_path))
            wxMessageBox( _("Could not launch default browser. Check your Internet connection") );
    } else if (id == m_download_id) {
        DownloadSatImages();
    }
}

void squiddio_pi::RefreshLayer()
{
    wxString layerContents;
    m_bDownloadCancelled = false;

    if (CheckIsOnline())
        layerContents = DownloadLayer(
        _T("/places/download_xml_layers.xml?src=ocpn_plugin&version=")+g_UrlVersion+
        _T("&region=")+ m_rgn_to_dld +
        _T("&squiddio_id=")+UrlEncode(g_Email)+_T("&api_key=")+UrlEncode(g_ApiKey)
        );

    wxString gpxFilePath = layerdir;
    appendOSDirSlash(&gpxFilePath);
    gpxFilePath.Append(_T("SQ_") + m_rgn_to_dld + _T(".gpx"));

    // The POIs already on the chart and on disk are only replaced by good new ones
    if (m_bDownloadCancelled) {
        wxLogMessage( _T("squiddio_pi: Download cancelled") );
    } else if (layerContents.length() == 0) {
        wxLogMessage( _T("squiddio_pi: Server not responding. Check your Internet connection") );
        wxMessageBox( ServerDownMessage() + _T("\n\n") + _("Your saved POIs have not been changed.") );
    } else if (layerContents.length() < 400 && !layerContents.Strip(wxString::both).StartsWith(_T("<"))) {
        wxLogMessage( _T("squiddio_pi: No destinations available for the region") );
        wxMessageBox( layerContents );
    } else if (!IsValidGpx(layerContents, false)) {
        // a web page, such as "502 Bad Gateway"
        wxLogMessage( _T("squiddio_pi: The server returned an error page") );
        wxMessageBox( ServerDownMessage() + _T("\n\n") + _("Your saved POIs have not been changed.") );
    } else if (!IsValidGpx(layerContents, true)) {
        wxLogMessage( _T("squiddio_pi: No destinations available for the region") );
        wxMessageBox( _("sQuidd.io has no POIs for this region.") + _T("\n\n") + _("Your saved POIs have not been changed.") );
    } else if (SaveLayer(layerContents, gpxFilePath)) {
        RemoveLayerFile(gpxFilePath);
        Layer * new_layer = LoadLayer(gpxFilePath, m_rgn_to_dld);
        new_layer->SetVisibleNames(false);
        RenderLayerContentsOnChart(new_layer, true);
        wxLogMessage( _T("squiddio_pi: Local destinations have been updated") );
    } else
        wxMessageBox( _("The downloaded POIs could not be saved.") + _T("\n\n") + _("Your saved POIs have not been changed.") );
}

// Take the layer loaded from this file off the chart and free it and its POIs
void squiddio_pi::RemoveLayerFile(const wxString& file_path) {
    LayerList::iterator it = pLayerList->begin();
    while (it != pLayerList->end()) {
        Layer * l = (Layer *) (*it);
        ++it;
        if (l->m_LayerFileName != file_path) continue;

        PoiList pois;
        for (PoiList::iterator p = pPoiMan->GetWaypointList()->begin();
                p != pPoiMan->GetWaypointList()->end(); ++p)
            if ((*p)->m_LayerID == l->m_LayerID) pois.Append(*p);
        for (PoiList::iterator p = pois.begin(); p != pois.end(); ++p) {
            HidePOI(*p);
            delete *p;  // also removes it from pPoiMan
        }
        if (local_sq_layer == l) local_sq_layer = NULL;
        pLayerList->DeleteObject(l);
        delete l;
    }
}

// False for a server error page. With need_points, also false if there are no POIs.
bool squiddio_pi::IsValidGpx(const wxString& contents, bool need_points) {
    pugi::xml_document doc;
    const wxScopedCharBuffer buf = contents.ToUTF8();
    if (!doc.load_buffer(buf.data(), buf.length(), pugi::parse_default, pugi::encoding_utf8))
        return false;
    pugi::xml_node gpx = doc.child("gpx");
    return gpx && (!need_points || gpx.child("wpt"));
}

// Percent-encode a value for use in a URL or in form data
wxString squiddio_pi::UrlEncode(const wxString& value) {
    wxString res;
    const wxScopedCharBuffer buf = value.ToUTF8();
    for (size_t i = 0; i < buf.length(); i++) {
        unsigned char c = buf.data()[i];
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')
                || c == '-' || c == '_' || c == '.' || c == '~')
            res += (wxChar) c;
        else
            res += wxString::Format(_T("%%%02X"), (unsigned int) c);
    }
    return res;
}

wxString squiddio_pi::ServerDownMessage()
{
    if (!CheckIsOnline())
        return _("There is no Internet connection, so the sQuidd.io server cannot be reached.");
    return _("The sQuidd.io server is not responding. It may be down. Please try again later.");
}

// Returns the server's reply, empty if it could not be reached
wxString squiddio_pi::DownloadLayer(wxString url_path) {

    wxString res = wxEmptyString;
    wxString fn = wxFileName::CreateTempFileName( _T("squiddio_pi") );    
    
    _OCPN_DLStatus result = OCPN_downloadFile( g_DomainName + url_path, fn, _("Downloading"), _("Downloading: "), wxNullBitmap, m_parent_window, OCPN_DLDS_ELAPSED_TIME|OCPN_DLDS_AUTO_CLOSE|OCPN_DLDS_SIZE|OCPN_DLDS_SPEED|OCPN_DLDS_REMAINING_TIME, 10 );


    if( result == OCPN_DL_NO_ERROR )
    {
        wxFile f( fn );
        f.ReadAll( &res );
        f.Close();
    }
    else
        wxLogMessage(_T("Squiddio_pi: unable to connect to host"));
    m_bDownloadCancelled = (result == OCPN_DL_ABORTED);
    if (wxFileExists( fn ))
        wxRemoveFile( fn );
    return res;
}

// Returns true if the layer was saved. If not, an existing file is left as it was.
bool squiddio_pi::SaveLayer(wxString layerStr, wxString file_path) {
    if (wxFile::Exists(file_path))
        wxLogMessage(_T("squiddio_pi: updating existing layer file"));
    else
        wxLogMessage(_T("squiddio_pi: creating new layer file"));

    wxString tmp_path = file_path + _T(".tmp");
    wxFile gpxFile;
    bool saved = gpxFile.Create(tmp_path, true) && gpxFile.Write(layerStr);
    if (gpxFile.IsOpened())
        saved = gpxFile.Close() && saved;
    if (saved)
        saved = wxRenameFile(tmp_path, file_path, true);
    if (!saved) {
        wxLogMessage(_T("squiddio_pi: unable to create layer file"));
        if (wxFileExists(tmp_path))
            wxRemoveFile(tmp_path);
    }
    return saved;
}

bool squiddio_pi::CheckIsOnline()
{
    return OCPN_isOnline();
}

Layer * squiddio_pi::GetLocalLayer() {
    LayerList::iterator it;
    int index = 0;
    wxString layer_name = _T("SQ_") + local_region;
    Layer *lay = NULL;

    for (it = (*pLayerList).begin(); it != (*pLayerList).end(); ++it, ++index) {
        Layer * l = (Layer *) (*it);
        if (l->m_LayerName == layer_name) {
            lay = l;
            break;
        }
    }
    return lay;
}

void squiddio_pi::appendOSDirSlash(wxString* pString) {
    wxChar sep = wxFileName::GetPathSeparator();
    if (pString->Last() != sep)
        pString->Append(sep);
}

int squiddio_pi::GetAPIVersionMajor() 
{
    return OCPN_API_VERSION_MAJOR;
}

int squiddio_pi::GetAPIVersionMinor()
{
    return OCPN_API_VERSION_MINOR;
}

int squiddio_pi::GetPlugInVersionMajor()
{
    return PLUGIN_VERSION_MAJOR;
}

int squiddio_pi::GetPlugInVersionMinor()
{
    return PLUGIN_VERSION_MINOR;
}

int squiddio_pi::GetPlugInVersionPatch()
{
    return PLUGIN_VERSION_PATCH;
}

int squiddio_pi::GetPlugInVersionPost()
{
    return PLUGIN_VERSION_TWEAK;
}

//wxBitmap *squiddio_pi::GetPlugInBitmap()
//{
//    return _img_plugin_logo;
//}

// Shipdriver uses the climatology_panel.png file to make the bitmap.
wxBitmap *squiddio_pi::GetPlugInBitmap()  { return &m_panelBitmap; }
// End of shipdriver process


wxString squiddio_pi::GetCommonName()
{
    return _T(PLUGIN_COMMON_NAME);
}

wxString squiddio_pi::GetShortDescription()
{
    return _(PLUGIN_SHORT_DESCRIPTION);
}

wxString squiddio_pi::GetLongDescription()
{
    return _(PLUGIN_LONG_DESCRIPTION);
}

bool squiddio_pi::RenderOverlay(wxDC &dc, PlugIn_ViewPort *vp)
{
    // supperseded by RenderOverlayMultiCanvas in API v. 116?
    return false;
}

bool squiddio_pi::RenderGLOverlay(wxGLContext *pcontext, PlugIn_ViewPort *vp)
{
    // supperseded by RenderglOverlayMultiCanvas in API v 116?
    return false;
}

bool squiddio_pi::RenderOverlayMultiCanvas(wxDC &dc, PlugIn_ViewPort *vp, int canvasIndex) {
    return SaveViewPort(vp);
}

bool squiddio_pi::RenderGLOverlayMultiCanvas(wxGLContext *pcontext, PlugIn_ViewPort *vp, int canvasIndex) {
    return SaveViewPort(vp);
}

// Keep one copy of the viewport, for DownloadSatImages()
bool squiddio_pi::SaveViewPort(PlugIn_ViewPort *vp) {
    if (!vp) return false;
    if (m_vp) *m_vp = *vp;
    else m_vp = new PlugIn_ViewPort(*vp);
    return true;
}

int squiddio_pi::GetToolbarToolCount(void) {
    return 1;
}

void squiddio_pi::PreferencesDialog(wxWindow* parent) {
    {
        SquiddioPrefsDialog * dialog = new SquiddioPrefsDialog(*this,
                m_parent_window);
        dialog->m_pfdDialog = NULL;
        if (   g_ViewMarinas == true && g_ViewAnchorages == true && g_ViewDocks == true 
            && g_ViewYachtClubs == true && g_ViewMoorings == true && g_ViewFuelStations == true 
            && g_ViewBoatYards == true && g_ViewRamps == true && g_ViewOthers == true) {
            dialog->m_checkBoxAll->SetValue(true);
            dialog->m_checkBoxMarinas->Enable(false);
            dialog->m_checkBoxAnchorages->Enable(false);
            dialog->m_checkBoxDocks->Enable(false);
            dialog->m_checkBoxYachtClubs->Enable(false);
            dialog->m_checkBoxMoorings->Enable(false);
            dialog->m_checkBoxFuelStations->Enable(false);
            dialog->m_checkBoxBoatYards->Enable(false);
            dialog->m_checkBoxRamps->Enable(false);
            dialog->m_checkBoxOthers->Enable(false);

        } else {
            dialog->m_checkBoxAll->SetValue(false);
        }

        dialog->m_choiceHowOften->SetSelection(g_PostPeriod);
        dialog->m_choiceReceive->SetSelection(g_RetrievePeriod);
        dialog->m_textSquiddioID->SetValue(g_Email);
        dialog->m_textApiKey->SetValue(g_ApiKey);
        if(g_OCPN) dialog->m_radioBoxOCPNorOD->SetSelection(0);
        else dialog->m_radioBoxOCPNorOD->SetSelection(1);
        
        dialog->m_checkBoxMarinas->SetValue(g_ViewMarinas);
        dialog->m_checkBoxAnchorages->SetValue(g_ViewAnchorages);
        dialog->m_checkBoxDocks->SetValue(g_ViewDocks);
        dialog->m_checkBoxYachtClubs->SetValue(g_ViewYachtClubs);
        dialog->m_checkBoxMoorings->SetValue(g_ViewMoorings);
        dialog->m_checkBoxFuelStations->SetValue(g_ViewFuelStations);
        dialog->m_checkBoxBoatYards->SetValue(g_ViewBoatYards);
        dialog->m_checkBoxRamps->SetValue(g_ViewRamps);
        dialog->m_checkBoxAIS->SetValue(g_ViewAIS);
        dialog->m_checkBoxNDBC->SetValue(g_ViewNDBC);
        dialog->m_checkBoxShipRep->SetValue(g_ViewShipRep);
        dialog->m_checkBoxOthers->SetValue(g_ViewOthers);
        
        dialog->m_checkBoxShowName->SetValue(g_bODTextPointShowName);
        dialog->m_choicePosition->SetSelection(g_iODTextPointTextPosition);
        dialog->m_colourPickerText->SetColour(g_colourODDefaultTextColour);
        dialog->m_colourPickerBackgroundColour->SetColour(g_colourODDefaultTextBackgroundColour);
        dialog->m_sliderBackgroundTransparency->SetValue(g_iODTextBackgroundTransparency);
        dialog->m_staticTextFontFaceExample->SetFont(g_fontODDisplayTextFont);
        dialog->m_radioBoxShowDisplayText->SetSelection(g_iTextPointDisplayTextWhen);
        dialog->m_textZoomLevels->SetValue(g_ZoomLevels); 
        dialog->m_dirPickerDownload->SetPath(g_BaseChartDir);
        dialog->m_checkBoxVPMap->SetValue(g_DownloadVPMap);
        dialog->m_checkBoxDelGpxs->SetValue(g_DelGpxs);
        dialog->m_checkBoxSendNmea->SetValue(g_SendNmea);

        wxString version = _("sQuiddio plugin version: ")+wxString::Format(wxT("%i"),PLUGIN_VERSION_MAJOR) +_T(".")+ wxString::Format(wxT("%i"),PLUGIN_VERSION_MINOR) +_T(".") + wxString::Format(wxT("%i"),PLUGIN_VERSION_PATCH) +_T(".") + wxString::Format(wxT("%i"),PLUGIN_VERSION_TWEAK);

        dialog->m_version->SetLabel(version);

        if (g_PostPeriod > 0 || g_RetrievePeriod > 0) {
            dialog->m_textSquiddioID->Enable(true);
            dialog->m_textApiKey->Enable(true);
        }

        int curr_retrieve_period = g_RetrievePeriod;
        int curr_post_period = g_PostPeriod;

        if(!m_bDoneODAPIVersionCall) {
            GetODAPI();
            AddODIcons();
        }
        
        if(m_bDoneODAPIVersionCall) {
            if(!m_bODAPIOK) {
                wxString sMsg;
                if(!m_bODAPIMessageShown) {
                    m_bODAPIMessageShown = true;
                    sMsg.Printf(_("OD Text Points not available, wrong version of API") + "\nSquiddio API Major: %i, Minor %i, OD API Major: %i, Minor %i", ODAPI_VERSION_MAJOR, ODAPI_VERSION_MINOR, m_iODAPIVersionMajor, m_iODAPIVersionMinor);
//                    wxMessageBox(sMsg, wxMessageBoxCaptionStr, wxOK | wxCENTRE | wxSTAY_ON_TOP);
//					wxMessageBox(sMsg, _T("Message"), wxOK | wxCENTRE | wxSTAY_ON_TOP);
                      OCPNMessageBox_PlugIn(NULL, sMsg, _T("Message"), wxOK | wxCENTRE | wxSTAY_ON_TOP);

                }
                sMsg.Printf(_("squiddio_pi: OD Text Points cannot be used, wrong version of API.") + "\nSquiddio API Major : %i, Minor %i, OD API Major : %i, Minor %i", ODAPI_VERSION_MAJOR, ODAPI_VERSION_MINOR, m_iODAPIVersionMajor, m_iODAPIVersionMinor);
                wxLogMessage(sMsg);
                dialog->m_radioBoxOCPNorOD->SetSelection(0);
                dialog->m_radioBoxOCPNorOD->Disable();
            } else
                dialog->m_radioBoxOCPNorOD->Enable();
        } else {
            dialog->m_radioBoxOCPNorOD->SetSelection(0);
            dialog->m_radioBoxOCPNorOD->Disable();
        }
        
#ifndef __OCPN__ANDROID__        
        dialog->m_fgMainSizer->SetMinSize(dialog->m_fgSubSizer->ComputeFittingClientSize(dialog));
        dialog->SetMinClientSize(dialog->m_fgMainSizer->ComputeFittingClientSize(dialog));
        dialog->GetSizer()->Fit(dialog);
        dialog->Layout();

#else        
        wxWindow *ccwin = GetOCPNCanvasWindow();

        if( ccwin ){
          int xmax = ccwin->GetSize().GetWidth();
          int ymax = ccwin->GetParent()->GetSize().GetHeight();  // This would be the Frame itself
          dialog->SetSize( xmax, ymax );
          dialog->Layout();
          dialog->Move(0,0);
        }
#endif        

        wxColour cl;
        GetGlobalColor(_T("DILG1"), &cl);
        dialog->SetBackgroundColour(cl);

        bool l_bChanged = false;
        if (dialog->ShowModal() == wxOK) {
            if(g_PostPeriod != dialog->m_choiceHowOften->GetSelection()) {
                g_PostPeriod = dialog->m_choiceHowOften->GetSelection();
                l_bChanged = true;
            }
            if(g_RetrievePeriod != dialog->m_choiceReceive->GetSelection()) {
                g_RetrievePeriod = dialog->m_choiceReceive->GetSelection();
                l_bChanged = true;
            }
            if(g_Email != dialog->m_textSquiddioID->GetValue().Trim()) {
                g_Email = dialog->m_textSquiddioID->GetValue().Trim();
                l_bChanged = true;
            }
            if(g_ApiKey != dialog->m_textApiKey->GetValue().Trim()) {
                g_ApiKey = dialog->m_textApiKey->GetValue().Trim();
                l_bChanged = true;
            }
            if(g_ViewMarinas != dialog->m_checkBoxMarinas->GetValue()) {
                g_ViewMarinas = dialog->m_checkBoxMarinas->GetValue();
                l_bChanged = true;
            }
            if(g_ViewAnchorages != dialog->m_checkBoxAnchorages->GetValue()) {
                g_ViewAnchorages = dialog->m_checkBoxAnchorages->GetValue();
                l_bChanged = true;
            }
            if(g_ViewDocks != dialog->m_checkBoxDocks->GetValue()) {
                g_ViewDocks = dialog->m_checkBoxDocks->GetValue();
                l_bChanged = true;
            }
            if(g_ViewYachtClubs != dialog->m_checkBoxYachtClubs->GetValue()) {
                g_ViewYachtClubs = dialog->m_checkBoxYachtClubs->GetValue();
                l_bChanged = true;
            }
            if(g_ViewMoorings != dialog->m_checkBoxMoorings->GetValue()) {
                g_ViewMoorings = dialog->m_checkBoxMoorings->GetValue();
                l_bChanged = true;
            }
            if(g_ViewFuelStations != dialog->m_checkBoxFuelStations->GetValue()) {
                g_ViewFuelStations = dialog->m_checkBoxFuelStations->GetValue();
                l_bChanged = true;
            }
            if(g_ViewBoatYards != dialog->m_checkBoxBoatYards->GetValue()) {
                g_ViewBoatYards = dialog->m_checkBoxBoatYards->GetValue();
                l_bChanged = true;
            }
            if(g_ViewRamps != dialog->m_checkBoxRamps->GetValue()) {
                g_ViewRamps = dialog->m_checkBoxRamps->GetValue();
                l_bChanged = true;
            }
            if(g_ViewAIS != dialog->m_checkBoxAIS->GetValue()) {
                g_ViewAIS = dialog->m_checkBoxAIS->GetValue();
                l_bChanged = true;
            }
            if(g_ViewNDBC != dialog->m_checkBoxNDBC->GetValue()) {
                g_ViewNDBC = dialog->m_checkBoxNDBC->GetValue();
                l_bChanged = true;
            }
            if(g_ViewShipRep != dialog->m_checkBoxShipRep->GetValue()) {
                g_ViewShipRep = dialog->m_checkBoxShipRep->GetValue();
                l_bChanged = true;
            }
            if(g_DelGpxs != dialog->m_checkBoxDelGpxs->GetValue()) {
                g_DelGpxs = dialog->m_checkBoxDelGpxs->GetValue();
                l_bChanged = true;
            }
            if(g_SendNmea != dialog->m_checkBoxSendNmea->GetValue()) {
                g_SendNmea = dialog->m_checkBoxSendNmea->GetValue();
                l_bChanged = true;
            }
            if(g_ViewOthers != dialog->m_checkBoxOthers->GetValue()) {
                g_ViewOthers = dialog->m_checkBoxOthers->GetValue();
                l_bChanged = true;
            }
            if(g_bODTextPointShowName != dialog->m_checkBoxShowName->GetValue()) {
                g_bODTextPointShowName = dialog->m_checkBoxShowName->GetValue();
                l_bChanged = true;
            }
            if(g_iODTextPointTextPosition != dialog->m_choicePosition->GetSelection()) {
                g_iODTextPointTextPosition = dialog->m_choicePosition->GetSelection();
                l_bChanged = true;
            }
            if(g_colourODDefaultTextColour != dialog->m_colourPickerText->GetColour()) {
                g_colourODDefaultTextColour = dialog->m_colourPickerText->GetColour();
                l_bChanged = true;
            }
            if(g_colourODDefaultTextBackgroundColour != dialog->m_colourPickerBackgroundColour->GetColour()) {
                g_colourODDefaultTextBackgroundColour = dialog->m_colourPickerBackgroundColour->GetColour();
                l_bChanged = true;
            }
            if(g_iODTextBackgroundTransparency != dialog->m_sliderBackgroundTransparency->GetValue()) {
                g_iODTextBackgroundTransparency = dialog->m_sliderBackgroundTransparency->GetValue();
                l_bChanged = true;
            }
            if(g_fontODDisplayTextFont != dialog->m_staticTextFontFaceExample->GetFont()) {
                g_fontODDisplayTextFont = dialog->m_staticTextFontFaceExample->GetFont();
                l_bChanged = true;
            }
            if(g_iTextPointDisplayTextWhen != dialog->m_radioBoxShowDisplayText->GetSelection()) {
                g_iTextPointDisplayTextWhen = dialog->m_radioBoxShowDisplayText->GetSelection();
                l_bChanged = true;
            }

            if( g_ZoomLevels != dialog->m_textZoomLevels->GetValue()) {
                g_ZoomLevels = dialog->m_textZoomLevels->GetValue();
                l_bChanged = true;
            }
            if (g_ZoomLevels == wxEmptyString) {
               wxMessageBox(_("Please specify at least one zoom level")); 
            }
            const wxChar * sep2 = _T(",");
            wxArrayString zooms = wxSplit(g_ZoomLevels, * sep2);
            for (size_t i=0; i < zooms.GetCount(); i++ ) {
                if (zooms[i] == wxEmptyString || wxAtoi(zooms[i]) < 10 || wxAtoi(zooms[i]) > 18) {
                    wxMessageBox(_("Zoom Levels must be betweeen 10 and 18"));
                    break;
                }
            }
            if( g_BaseChartDir != dialog->m_dirPickerDownload->GetPath()) {
                g_BaseChartDir = dialog->m_dirPickerDownload->GetPath();
                l_bChanged = true;
            }
            if( g_DownloadVPMap != dialog->m_checkBoxVPMap->GetValue()) {
                g_DownloadVPMap = dialog->m_checkBoxVPMap->GetValue();
                l_bChanged = true;
            }

            if ((g_RetrievePeriod > 0 || g_PostPeriod > 0) && (g_Email.Length() == 0 || g_ApiKey.Length() == 0))
            {
                wxMessageBox(_("Log sharing was not activated. Please enter your sQuiddio user ID and API Key.") + "\n\n" + _("To obtain your API Key, log into sQuidd.io") + "(http://squidd.io)," + _("click on Preferences in the top blue bar, then select the 'Numbers & Keys' tab."));
                g_RetrievePeriod=0;
                g_PostPeriod    =0;
            }

            SetLogsWindow();

            if (m_plogs_window) {
                if (g_RetrievePeriod != curr_retrieve_period){
                    if (g_RetrievePeriod > 0){
                        m_plogs_window->g_RetrieveSecs = period_secs(g_RetrievePeriod);
                        m_plogs_window->SetRecTimer(period_secs(g_RetrievePeriod));
                    }else{
                        m_plogs_window->SetRecTimer(0);
                    }
                }
                if (g_PostPeriod != curr_post_period){
                    if (g_PostPeriod > 0){
                        m_plogs_window->g_SendSecs = period_secs(g_PostPeriod);
                        m_plogs_window->SetSenTimer(period_secs(g_PostPeriod));
                    }else{
                        m_plogs_window->SetSenTimer(0);
                    }
                }
                if (g_RetrievePeriod > 0 || g_PostPeriod > 0)
                    m_plogs_window->m_pRefreshTimer->Start(5000);
                m_plogs_window->m_ErrorCondition = wxEmptyString;
            }

            Layer * l;
            LayerList::iterator it;
            for (it = (*pLayerList).begin(); it != (*pLayerList).end(); ++it ) {
                l = (Layer *) (*it);
                if (l->m_LayerName.Contains(_T("logs")))
                    l->m_bIsVisibleOnChart = g_RetrievePeriod > 0;
            }

            SaveConfig();

            if(dialog->m_radioBoxOCPNorOD->GetSelection() == 0)
                SwitchPointType(OCPN_WAYPOINTS, l_bChanged);
            else
                SwitchPointType(OD_TEXTPOINTS, l_bChanged);
        }
        dialog->Destroy();
        delete dialog;
    }
}
void squiddio_pi::ShowPreferencesDialog(wxWindow* parent) {
    PreferencesDialog(parent);
}

void squiddio_pi::SetLogsWindow() {
    if (g_Email.Length() > 0 && g_ApiKey.Length() > 0
            && (g_PostPeriod > 0 || g_RetrievePeriod > 0)) {
        // auth info available and either log type requested: open status window
        if (!m_plogs_window)
        {
            // open window if not yet open
            m_plogs_window = new logsWindow(this, m_parent_window, wxID_ANY);

            m_AUImgr = GetFrameAuiManager();
            m_AUImgr->AddPane(m_plogs_window);
            m_AUImgr->GetPane(m_plogs_window).Name(_T("Demo Window Name"));
            m_AUImgr->GetPane(m_plogs_window).Float();
            m_AUImgr->GetPane(m_plogs_window).FloatingPosition(300, 600);
            m_AUImgr->GetPane(m_plogs_window).Caption(_("sQuiddio log updates (drag this to the bottom to minimize)"));
            m_AUImgr->GetPane(m_plogs_window).CaptionVisible(false);
            m_AUImgr->GetPane(m_plogs_window).GripperTop(false);
            m_AUImgr->GetPane(m_plogs_window).CloseButton(true);
//             m_AUImgr->GetPane(m_plogs_window).PinButton(true);  // can't get the pane to be floatable when docked
//             m_AUImgr->GetPane(m_plogs_window).Floatable(true);
        }
        // now make it visible
        m_AUImgr->GetPane(m_plogs_window).Show(true);
        m_AUImgr->Update();

    } else if (m_plogs_window) {
        // log updates no longer requested: hide status window and stop timer

        m_AUImgr->GetPane(m_plogs_window).Show(false);
        m_AUImgr->Update();
//         delete m_plogs_window;
    }
}

void squiddio_pi::OnToolbarToolCallback(int id) {
    PreferencesDialog(m_parent_window);
}
void squiddio_pi::SetPluginMessage(wxString &message_id, wxString &message_body) {
    g_psJSON->ProcessMessage(message_id, message_body);
    return;
}
void squiddio_pi::SetPositionFixEx(PlugIn_Position_Fix_Ex &pfix) {

}
void squiddio_pi::SetNMEASentence(wxString &sentence) {
    if (m_plogs_window && g_PostPeriod > 0)
        m_plogs_window->SetSentence(sentence);
}

void squiddio_pi::OnThreadActionFinished(SquiddioEvent& event)
{
    //Whatever is needed after an action was performed in the background
}

void squiddio_pi::GetODAPI()
{
    wxJSONValue jMsg;
    wxJSONWriter writer;
    wxString    MsgString;
    
    jMsg[wxT("Source")] = wxT("SQUIDDIO_PI");
    jMsg[wxT("Type")] = wxT("Request");
    jMsg[wxT("Msg")] = wxT("Version");
    jMsg[wxT("MsgId")] = wxT("Version");
    writer.Write( jMsg, MsgString );
    SendPluginMessage( wxS("OCPN_DRAW_PI"), MsgString );
    if(g_ReceivedODAPIMessage == wxEmptyString) return;
    
    if(g_ReceivedODAPIMessage != wxEmptyString &&  g_ReceivedODAPIJSONMsg[wxT("MsgId")].AsString() == wxS("Version")) {
        m_iODVersionMajor = g_ReceivedODAPIJSONMsg[wxS("Major")].AsInt();
        m_iODVersionMinor = g_ReceivedODAPIJSONMsg[wxS("Minor")].AsInt();
        m_iODVersionPatch = g_ReceivedODAPIJSONMsg[wxS("Patch")].AsInt();
        m_bDoneODVersionCall = true;
    } else {
        m_iODVersionMajor = -1;
        m_iODVersionMinor = -1;
        m_iODVersionPatch = -1;
    }
    
    if(m_bDoneODVersionCall) {
        wxJSONValue jMsg1;
        jMsg1[wxT("Source")] = wxT("SQUIDDIO_PI");
        jMsg1[wxT("Type")] = wxT("Request");
        jMsg1[wxT("Msg")] = wxS("GetAPIAddresses");
        jMsg1[wxT("MsgId")] = wxS("GetAPIAddresses");
        writer.Write( jMsg1, MsgString );
        SendPluginMessage( wxS("OCPN_DRAW_PI"), MsgString );
        if(g_ReceivedODAPIMessage != wxEmptyString &&  g_ReceivedODAPIJSONMsg[wxT("MsgId")].AsString() == wxS("GetAPIAddresses")) {
            m_bDoneODAPIVersionCall = true;
            
            m_iODAPIVersionMajor = g_ReceivedODAPIJSONMsg[_T("ODAPIVersionMajor")].AsInt();
            m_iODAPIVersionMinor = g_ReceivedODAPIJSONMsg[_T("ODAPIVersionMinor")].AsInt();
            if(m_iODAPIVersionMajor >= ODAPI_VERSION_MAJOR && m_iODAPIVersionMinor >= ODAPI_VERSION_MINOR ) m_bODAPIOK = true;
            else g_OCPN = OCPN_WAYPOINTS;
            
            wxString sptr = g_ReceivedODAPIJSONMsg[_T("OD_FindPointInAnyBoundary")].AsString();
            if(sptr != _T("null")) {
                sscanf(sptr.To8BitData().data(), "%p", &m_pOD_FindPointInAnyBoundary);
                m_bODFindPointInAnyBoundary = true;
            }
            sptr = g_ReceivedODAPIJSONMsg[_T("OD_FindClosestBoundaryLineCrossing")].AsString();
            if(sptr != _T("null")) {
                sscanf(sptr.To8BitData().data(), "%p", &m_pODFindClosestBoundaryLineCrossing);
                m_bODFindClosestBoundaryLineCrossing = true;
            }
            sptr = g_ReceivedODAPIJSONMsg[_T("OD_FindFirstBoundaryLineCrossing")].AsString();
            if(sptr != _T("null")) {
                sscanf(sptr.To8BitData().data(), "%p", &m_pODFindFirstBoundaryLineCrossing);
                m_bODFindFirstBoundaryLineCrossing = true;
            }
            sptr = g_ReceivedODAPIJSONMsg[_T("OD_CreateBoundary")].AsString();
            if(sptr != _T("null")) {
                sscanf(sptr.To8BitData().data(), "%p", &m_pODCreateBoundary);
                m_bODCreateBoundary = true;
            }
            sptr = g_ReceivedODAPIJSONMsg[_T("OD_CreateBoundaryPoint")].AsString();
            if(sptr != _T("null")) {
                sscanf(sptr.To8BitData().data(), "%p", &m_pODCreateBoundaryPoint);
                m_bODCreateBoundaryPoint = true;
            }
            sptr = g_ReceivedODAPIJSONMsg[_T("OD_CreateTextPoint")].AsString();
            if(sptr != _T("null")) {
                sscanf(sptr.To8BitData().data(), "%p", &m_pODCreateTextPoint);
                m_bODCreateTextPoint = true;
            }
            sptr = g_ReceivedODAPIJSONMsg[_T("OD_DeleteTextPoint")].AsString();
            if(sptr != _T("null")) {
                sscanf(sptr.To8BitData().data(), "%p", &m_pODDeleteTextPoint);
                m_bODDeleteTextPoint = true;
            }
            sptr = g_ReceivedODAPIJSONMsg[_T("OD_AddPointIcon")].AsString();
            if(sptr != _T("null")) {
                sscanf(sptr.To8BitData().data(), "%p", &m_pODAddPointIcon);
                m_bODAddPointIcon = true;
            }
            sptr = g_ReceivedODAPIJSONMsg[_T("OD_DeletePointIcon")].AsString();
            if(sptr != _T("null")) {
                sscanf(sptr.To8BitData().data(), "%p", &m_pODDeletePointIcon);
                m_bODDeletePointIcon = true;
            }
        }
    }
    
#ifdef _DEBUG
    DEBUGST("OD Version: Major: ");
    DEBUGCONT(m_iODVersionMajor);
    DEBUGCONT(", Minor: ");
    DEBUGCONT(m_iODVersionMinor);
    DEBUGCONT(", Patch: ");
    DEBUGEND(m_iODVersionPatch);
    DEBUGST("ODAPI Version: Major: ");
    DEBUGCONT(m_iODAPIVersionMajor);
    DEBUGCONT(", Minor: ");
    DEBUGEND(m_iODAPIVersionMinor);
    
    wxString l_avail;
    wxString l_notavail;
    if(m_bODFindPointInAnyBoundary) l_avail.Append(_T("OD_FindPointInAnyBoundary\n"));
    if(m_bODFindClosestBoundaryLineCrossing) l_avail.Append(_T("OD_FindClosestBoundaryLineCrossing\n"));
    if(m_bODFindFirstBoundaryLineCrossing) l_avail.Append(_T("OD_FindFirstBoundaryLineCrossing\n"));
    if(m_bODCreateBoundary) l_avail.Append(_T("OD_CreateBoundary\n"));
    if(m_bODCreateBoundaryPoint) l_avail.Append(_T("OD_CreateBoundaryPoint\n"));
    if(m_bODCreateTextPoint) l_avail.Append(_T("OD_CreateTextPoint\n"));
    if(m_bODDeleteTextPoint) l_avail.Append(_T("OD_DeleteTextPoint\n"));
    if(m_bODAddPointIcon) l_avail.Append(_T("OD_AddPointIcon\n"));
    if(m_bODDeletePointIcon) l_avail.Append(_T("OD_DeletePointIcon\n"));
    DEBUGST("The following ODAPI's are available:\n");
    DEBUGEND(l_avail);
    
    if(!m_bODFindPointInAnyBoundary) l_notavail.Append(_T("OD_FindPointInAnyBoundary\n"));
    if(!m_bODFindClosestBoundaryLineCrossing) l_notavail.Append(_T("OD_FindClosestBoundaryLineCrossing\n"));
    if(!m_bODFindFirstBoundaryLineCrossing) l_notavail.Append(_T("OD_FindFirstBoundaryLineCrossing\n"));
    if(!m_bODCreateBoundary) l_notavail.Append(_T("OD_CreateBoundary\n"));
    if(!m_bODCreateBoundaryPoint) l_notavail.Append(_T("OD_CreateBoundaryPoint\n"));
    if(!m_bODCreateTextPoint) l_notavail.Append(_T("OD_CreateTextPoint\n"));
    if(!m_bODDeleteTextPoint) l_notavail.Append(_T("OD_DeleteTextPoint\n"));
    if(!m_bODAddPointIcon) l_notavail.Append(_T("OD_AddPointIcon\n"));
    if(!m_bODDeletePointIcon) l_notavail.Append(_T("OD_DeletePointIcon\n"));
    DEBUGST("The following ODAPI's are not available:\n");
    DEBUGEND(l_notavail);
#endif    
}

void squiddio_pi::ResetODAPI()
{
    m_bDoneODVersionCall = false;
    m_bDoneODAPIVersionCall = false;
    m_bODAPIOK = false;
    m_iODAPIVersionMajor = 0;
    m_iODAPIVersionMinor = 0;
    m_iODVersionMinor = 0;
    m_iODVersionPatch = 0;
    g_squiddio_pi->m_bODFindPointInAnyBoundary = false;
    g_squiddio_pi->m_bODFindClosestBoundaryLineCrossing = false;
    g_squiddio_pi->m_bODFindFirstBoundaryLineCrossing = false;
    g_squiddio_pi->m_bODCreateBoundary = false;
    g_squiddio_pi->m_bODCreateBoundaryPoint = false;
    g_squiddio_pi->m_bODCreateTextPoint = false;
    g_squiddio_pi->m_bODDeleteTextPoint = false;
    g_squiddio_pi->m_bODAddPointIcon = false;
    g_squiddio_pi->m_bODDeletePointIcon = false;
}

void squiddio_pi::AddODIcons()
{
    if(!m_bODAddPointIcon || !m_bODAPIOK) return;
    
    AddPointIcon_t *pAPI = new AddPointIcon_t;
    pAPI->PointIcon = *_img_marina_grn;
    pAPI->PointIconName = _T("marina_grn");
    pAPI->PointIconDescription = _("Marina");
    m_pODAddPointIcon(pAPI);
    pAPI->PointIcon = *_img_anchor_blu;
    pAPI->PointIconName = _T("anchor_blu");
    pAPI->PointIconDescription = _("Anchorage");
    m_pODAddPointIcon(pAPI);
    pAPI->PointIcon = *_img_pier_yel;
    pAPI->PointIconName = _T("pier_yel"); 
    pAPI->PointIconDescription = _("Dock/Pier");
    m_pODAddPointIcon(pAPI);
    pAPI->PointIcon = *_img_club_pur;
    pAPI->PointIconName = _T("club_pur"); 
    pAPI->PointIconDescription = _("Yacht Club");
    m_pODAddPointIcon(pAPI);
    pAPI->PointIcon = *_img_moorings_blu;
    pAPI->PointIconName = _T("moorings_blu");
    pAPI->PointIconDescription = _("Mooring Buoys");
    m_pODAddPointIcon(pAPI);
    pAPI->PointIcon = *_img_fuelpump_red;
    pAPI->PointIconName = _T("fuelpump_red"); 
    pAPI->PointIconDescription = _("Fuel Station");
    m_pODAddPointIcon(pAPI);
    pAPI->PointIcon = *_img_ramp_grn;
    pAPI->PointIconName = _T("ramp_grn");
    pAPI->PointIconDescription = _("Boat Yard");
    m_pODAddPointIcon(pAPI);
    pAPI->PointIcon = *_img_ramp_azu;
    pAPI->PointIconName = _T("ramp_azu"); 
    pAPI->PointIconDescription = _("Boat Ramp");
    m_pODAddPointIcon(pAPI);
    pAPI->PointIcon = *_img_aton_gry;
    pAPI->PointIconName = _T("aton_gry"); 
    pAPI->PointIconDescription = _("AIS ATON Marker");
    m_pODAddPointIcon(pAPI);
    pAPI->PointIcon = *_img_aton_ora;
    pAPI->PointIconName = _T("aton_ora");
    pAPI->PointIconDescription = _("NDBC Buoy");
    m_pODAddPointIcon(pAPI);
    pAPI->PointIcon = *_img_aton_yel;
    pAPI->PointIconName = _T("aton_yel");
    pAPI->PointIconDescription = _("NDBC Ship");
    m_pODAddPointIcon(pAPI);
    pAPI->PointIcon = *_img_generic_grn;
    pAPI->PointIconName = _T("generic_grn");
    pAPI->PointIconDescription = _("Generic POI");
    m_pODAddPointIcon(pAPI);
    
    pAPI->PointIcon = *_img_logimg_N;
    pAPI->PointIconName = _T("logimg_N"); 
    pAPI->PointIconDescription = _("North");
    m_pODAddPointIcon(pAPI);
    pAPI->PointIcon = *_img_logimg_NE;
    pAPI->PointIconName = _T("logimg_NE"); 
    pAPI->PointIconDescription = _("North East");
    m_pODAddPointIcon(pAPI);
    pAPI->PointIcon = *_img_logimg_E;
    pAPI->PointIconName = _T("logimg_E"); 
    pAPI->PointIconDescription = _("East");
    m_pODAddPointIcon(pAPI);
    pAPI->PointIcon = *_img_logimg_SE;
    pAPI->PointIconName = _T("logimg_SE"); 
    pAPI->PointIconDescription = _("South East");
    m_pODAddPointIcon(pAPI);
    pAPI->PointIcon = *_img_logimg_S;
    pAPI->PointIconName = _T("logimg_S"); 
    pAPI->PointIconDescription = _("South");
    m_pODAddPointIcon(pAPI);
    pAPI->PointIcon = *_img_logimg_SW;
    pAPI->PointIconName = _T("logimg_SW"); 
    pAPI->PointIconDescription = _("South West");
    m_pODAddPointIcon(pAPI);
    pAPI->PointIcon = *_img_logimg_W;
    pAPI->PointIconName = _T("logimg_W"); 
    pAPI->PointIconDescription = _("West");
    m_pODAddPointIcon(pAPI);
    pAPI->PointIcon = *_img_logimg_NW;
    pAPI->PointIconName = _T("logimg_NW"); 
    pAPI->PointIconDescription = _("North West");
    m_pODAddPointIcon(pAPI);
    pAPI->PointIcon = *_img_logimg_C;
    pAPI->PointIconName = _T("logimg_C"); 
    pAPI->PointIconDescription = _("Checked in");
    m_pODAddPointIcon(pAPI);
    pAPI->PointIcon = *_img_logimg_U;
    pAPI->PointIconName = _T("logimg_U"); 
    pAPI->PointIconDescription = _("Unknown heading");
    m_pODAddPointIcon(pAPI);
}

void squiddio_pi::MoveDataDir(wxString old_dir, wxString new_dir )
{
    // move previous ( < v 1.2) data directory to plugins subdir
    wxDir dir;
    dir.Open(old_dir);
    if (dir.IsOpened()) {
        wxString filename;
        bool cont = dir.GetFirst(&filename);
        while (cont) {
            filename.Prepend(wxFileName::GetPathSeparator());
            wxCopyFile(old_dir + filename , new_dir + filename);
            wxRemoveFile(old_dir + filename);
            cont = dir.GetNext(&filename);
        }
    }
    wxRmDir(old_dir);
    wxLogMessage(_T("squiddio_pi: Moved all files to directory: ") + layerdir);
}


//---------------------------------------------- preferences dialog event handlers
void SquiddioPrefsDialog::OnCheckBoxAll(wxCommandEvent& event) {
    wxCheckBox *checkbox = (wxCheckBox*) event.GetEventObject();
    if (checkbox->IsChecked()) {
        m_checkBoxMarinas->SetValue(true);
        m_checkBoxAnchorages->SetValue(true);
        m_checkBoxDocks->SetValue(true);
        m_checkBoxYachtClubs->SetValue(true);
        m_checkBoxMoorings->SetValue(true);
        m_checkBoxFuelStations->SetValue(true);
        m_checkBoxBoatYards->SetValue(true);
        m_checkBoxRamps->SetValue(true);
        m_checkBoxOthers->SetValue(true);

        m_checkBoxMarinas->Enable(false);
        m_checkBoxAnchorages->Enable(false);
        m_checkBoxDocks->Enable(false);
        m_checkBoxYachtClubs->Enable(false);
        m_checkBoxMoorings->Enable(false);
        m_checkBoxFuelStations->Enable(false);
        m_checkBoxBoatYards->Enable(false);
        m_checkBoxRamps->Enable(false);
        m_checkBoxOthers->Enable(false);
    } else {
        m_checkBoxMarinas->Enable(true);
        m_checkBoxAnchorages->Enable(true);
        m_checkBoxDocks->Enable(true);
        m_checkBoxYachtClubs->Enable(true);
        m_checkBoxMoorings->Enable(true);
        m_checkBoxFuelStations->Enable(true);
        m_checkBoxBoatYards->Enable(true);
        m_checkBoxRamps->Enable(true);
        m_checkBoxOthers->Enable(true);
    }
}

void SquiddioPrefsDialog::OnSendNmea(wxCommandEvent& event) {
    wxCheckBox *checkbox = (wxCheckBox*) event.GetEventObject();
    if (checkbox->IsChecked())
        wxMessageBox(_("Your GPS positions and other navigational information will be sent to the server and may be shared with other sQuidd.io users. Check https://squidd.io/privacy for additional information."));
}

void SquiddioPrefsDialog::LaunchHelpPage(wxCommandEvent& event) {
    if (!wxLaunchDefaultBrowser(_T("http://squidd.io/faq#opencpn_setup")))
        wxMessageBox(
                _("Could not launch default browser. Check your Internet connection"));
    event.Skip();
}

void SquiddioPrefsDialog::OnButtonClickFonts( wxCommandEvent& event )
{
    if(m_pfdDialog) delete m_pfdDialog;
    
    wxFontData l_FontData;
    l_FontData.SetInitialFont( m_sq_pi.g_fontODDisplayTextFont );
    m_pfdDialog = new wxFontDialog( this, l_FontData );
    m_pfdDialog->Centre( wxBOTH );
    
    DimeWindow(m_pfdDialog);
    int iRet = m_pfdDialog->ShowModal();
    if(iRet == wxID_OK) {
        m_staticTextFontFaceExample->SetFont(m_pfdDialog->GetFontData().GetChosenFont());
        m_fgSizerODSettings->RecalcSizes();
        SendSizeEvent();
    }
}

