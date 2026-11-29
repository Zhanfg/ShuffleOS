#include <gtk/gtk.h>
#include <string>
#include <vector>
#include <thread>
#include "importer.h"
#include "i18n.h"
using i18n::tr;
static GtkWidget *window,*mode,*lossy,*button,*status;
static void start(GtkButton *,gpointer){
    GtkWidget *d=gtk_file_chooser_dialog_new(tr("Select music","选择音乐"),GTK_WINDOW(window),GTK_FILE_CHOOSER_ACTION_OPEN,tr("Cancel","取消"),GTK_RESPONSE_CANCEL,tr("Open","打开"),GTK_RESPONSE_ACCEPT,nullptr);
    gtk_file_chooser_set_select_multiple(GTK_FILE_CHOOSER(d),TRUE);
    if(gtk_dialog_run(GTK_DIALOG(d))!=GTK_RESPONSE_ACCEPT){gtk_widget_destroy(d);return;}
    GSList *files=gtk_file_chooser_get_filenames(GTK_FILE_CHOOSER(d));std::vector<std::string> paths;
    for(GSList *p=files;p;p=p->next){paths.emplace_back((char*)p->data);g_free(p->data);}g_slist_free(files);gtk_widget_destroy(d);
    d=gtk_file_chooser_dialog_new(tr("Select iPod volume or test folder","选择 iPod 存储卷或测试文件夹"),GTK_WINDOW(window),GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER,tr("Cancel","取消"),GTK_RESPONSE_CANCEL,tr("Select","选择"),GTK_RESPONSE_ACCEPT,nullptr);
    if(gtk_dialog_run(GTK_DIALOG(d))!=GTK_RESPONSE_ACCEPT){gtk_widget_destroy(d);return;}
    char *folder=gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(d));std::string root=folder;g_free(folder);gtk_widget_destroy(d);
    int rates[]={0,192,160,128,96,64};int idx=gtk_combo_box_get_active(GTK_COMBO_BOX(mode));if(idx<0||idx>5)return;
    int rate=rates[idx],allow=gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(lossy));gtk_widget_set_sensitive(button,FALSE);gtk_label_set_text(GTK_LABEL(status),tr("Importing... keep the volume connected.","正在导入，请保持存储设备连接。"));
    std::thread([paths,root,rate,allow](){
        unsigned success=0;std::string errors;
        for(auto &file:paths){char name[4096],err[4096];if(!shuffle_import(file.c_str(),root.c_str(),rate,allow,name,sizeof name,err,sizeof err))++success;else{gchar *name=g_path_get_basename(file.c_str());errors+=name;g_free(name);errors+=": "+i18n::error(err)+"\n";}}
        auto msg=new std::string(i18n::summary(success,paths.size())+"\n"+errors);
        g_idle_add([](gpointer p)->gboolean{auto m=static_cast<std::string*>(p);gtk_label_set_text(GTK_LABEL(status),m->c_str());delete m;gtk_widget_set_sensitive(button,TRUE);return G_SOURCE_REMOVE;},msg);
    }).detach();
}
int main(int argc,char **argv){
    gtk_init(&argc,&argv);const char *const *langs=g_get_language_names();i18n::init(langs&&langs[0]&&g_str_has_prefix(langs[0],"zh"));window=gtk_window_new(GTK_WINDOW_TOPLEVEL);gtk_window_set_title(GTK_WINDOW(window),tr("ShuffleImport - Native test","ShuffleImport - 音乐导入"));gtk_window_set_default_size(GTK_WINDOW(window),560,340);
    GtkWidget *header=gtk_header_bar_new();gtk_header_bar_set_title(GTK_HEADER_BAR(header),"ShuffleImport");gtk_header_bar_set_show_close_button(GTK_HEADER_BAR(header),TRUE);gtk_window_set_titlebar(GTK_WINDOW(window),header);
    auto box=gtk_box_new(GTK_ORIENTATION_VERTICAL,12);gtk_container_set_border_width(GTK_CONTAINER(box),20);gtk_container_add(GTK_CONTAINER(window),box);
    gtk_box_pack_start(GTK_BOX(box),gtk_label_new(tr("Import music into the selected volume /Music folder.","音乐将导入选定存储卷的 Music 文件夹。")),FALSE,FALSE,0);
    mode=gtk_combo_box_text_new();for(auto s:{tr("Preserve original","保留原始文件"),tr("Opus 192 kbps","Hi-Fi+ · 192 kbps"),tr("Opus 160 kbps","高音质 · 160 kbps"),tr("Opus 128 kbps","均衡 · 128 kbps"),tr("Opus 96 kbps","紧凑 · 96 kbps"),tr("Opus 64 kbps","极限容量 · 64 kbps")})gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(mode),s);
    gtk_combo_box_set_active(GTK_COMBO_BOX(mode),2);gtk_box_pack_start(GTK_BOX(box),mode,FALSE,FALSE,0);
    lossy=gtk_check_button_new_with_label(tr("Allow re-encoding lossy sources (quality loss)","允许有损音频再次编码（音质可能下降）"));gtk_box_pack_start(GTK_BOX(box),lossy,FALSE,FALSE,0);
    button=gtk_button_new_with_label(tr("Select music and destination","选择音乐和目标存储"));gtk_style_context_add_class(gtk_widget_get_style_context(button),"suggested-action");gtk_widget_set_size_request(button,-1,44);gtk_box_pack_start(GTK_BOX(box),button,FALSE,FALSE,0);g_signal_connect(button,"clicked",G_CALLBACK(start),nullptr);
    status=gtk_label_new(tr("Ready. Source files are not modified.","等待导入，原始文件不会被修改。"));gtk_label_set_line_wrap(GTK_LABEL(status),TRUE);gtk_box_pack_start(GTK_BOX(box),status,TRUE,TRUE,0);
    g_signal_connect(window,"delete-event",G_CALLBACK(+[](GtkWidget*,GdkEvent*,gpointer)->gboolean{return !gtk_widget_get_sensitive(button);}),nullptr);
    g_signal_connect(window,"destroy",G_CALLBACK(gtk_main_quit),nullptr);gtk_widget_show_all(window);gtk_main();return 0;
}
