package org.shuffleos.importer;

import androidx.appcompat.app.AppCompatActivity;
import androidx.appcompat.app.AppCompatDelegate;
import androidx.core.os.LocaleListCompat;
import androidx.core.view.ViewCompat;
import androidx.core.view.WindowCompat;
import androidx.core.view.WindowInsetsCompat;
import androidx.core.graphics.Insets;
import android.content.res.Configuration;
import android.view.ViewGroup;
import com.google.android.material.appbar.MaterialToolbar;
import com.google.android.material.button.MaterialButton;
import com.google.android.material.card.MaterialCardView;
import com.google.android.material.dialog.MaterialAlertDialogBuilder;
import com.google.android.material.materialswitch.MaterialSwitch;
import com.google.android.material.progressindicator.LinearProgressIndicator;
import com.google.android.material.textfield.MaterialAutoCompleteTextView;
import com.google.android.material.textfield.TextInputLayout;
import com.google.android.material.textview.MaterialTextView;
import com.google.android.material.color.MaterialColors;
import android.os.Bundle;
import android.os.SystemClock;
import android.hardware.usb.UsbDevice;
import android.hardware.usb.UsbManager;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.IntentFilter;
import android.media.AudioAttributes;
import android.media.AudioFormat;
import android.media.AudioTrack;
import android.media.AudioManager;
import android.media.AudioFocusRequest;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import android.content.Intent;
import android.database.Cursor;
import android.net.Uri;
import android.provider.DocumentsContract;
import android.provider.OpenableColumns;
import android.widget.*;
import android.view.View;
import java.io.*;
import java.util.*;
import java.util.concurrent.Executors;
import java.util.concurrent.ExecutorService;

public final class MainActivity extends AppCompatActivity {
    static { System.loadLibrary("shuffle_jni"); }
    private static native String importNative(String source,String root,int rate,boolean allow);
    private static native short[] previewNative(String source,int preset);
    private final ExecutorService worker=Executors.newSingleThreadExecutor();
    private final ArrayList<Uri> files=new ArrayList<>();
    private TextView status,connection,metrics,previewStatus;
    private MaterialButton previewA,previewB,previewStop;
    private Spinner fxMode;
    private volatile boolean stopPreview;
    private boolean previewing;
    private final BroadcastReceiver usbChanges=new BroadcastReceiver(){
        @Override public void onReceive(Context context,Intent intent){refreshConnection();}
    };
    private MaterialAutoCompleteTextView mode;
    private MaterialSwitch lossy;
    private MaterialButton select, target, start;
    private MaterialToolbar toolbar;
    private LinearProgressIndicator progress;
    private Uri tree;
    private boolean busy;
    private int selectedMode=2;
    private static final int[] RATES={0,192,160,128,96,64};
    private int dp(int n){return Math.round(n*getResources().getDisplayMetrics().density);}
    private MaterialTextView text(int id,int appearance){
        MaterialTextView v=new MaterialTextView(this);
        v.setText(id);v.setTextAppearance(appearance);return v;
    }
    private LinearLayout column(){
        LinearLayout v=new LinearLayout(this);v.setOrientation(LinearLayout.VERTICAL);return v;
    }
    private void add(LinearLayout parent,View child,int top){
        LinearLayout.LayoutParams p=new LinearLayout.LayoutParams(-1,-2);p.topMargin=dp(top);parent.addView(child,p);
    }
    private LinearLayout section(LinearLayout parent,int heading,int hint){
        MaterialCardView card=new MaterialCardView(this);
        card.setRadius(dp(20));card.setCardElevation(0);
        card.setStrokeWidth(dp(1));
        card.setStrokeColor(MaterialColors.getColor(card,com.google.android.material.R.attr.colorOutlineVariant));
        card.setCardBackgroundColor(MaterialColors.getColor(card,com.google.android.material.R.attr.colorSurface));
        LinearLayout body=column();body.setPadding(dp(20),dp(18),dp(20),dp(18));
        card.addView(body,new ViewGroup.LayoutParams(-1,-2));
        add(body,text(heading,com.google.android.material.R.style.TextAppearance_Material3_TitleLarge),0);
        if(hint!=0)add(body,text(hint,com.google.android.material.R.style.TextAppearance_Material3_BodyMedium),6);
        add(parent,card,12);return body;
    }
    private MaterialButton action(int label,boolean filled){
        MaterialButton b=new MaterialButton(this,null,filled?com.google.android.material.R.attr.materialButtonStyle:com.google.android.material.R.attr.materialButtonOutlinedStyle);
        b.setText(label);b.setAllCaps(false);b.setMinHeight(dp(48));return b;
    }
    @Override public void onCreate(Bundle saved) {
        super.onCreate(saved);
        if(saved!=null){
            ArrayList<Uri> restored=saved.getParcelableArrayList("files");
            if(restored!=null)files.addAll(restored);
            tree=saved.getParcelable("tree");
            selectedMode=Math.max(0,Math.min(RATES.length-1,saved.getInt("profile",2)));
        }
        WindowCompat.setDecorFitsSystemWindows(getWindow(),false);
        boolean dark=(getResources().getConfiguration().uiMode&Configuration.UI_MODE_NIGHT_MASK)==Configuration.UI_MODE_NIGHT_YES;
        WindowCompat.getInsetsController(getWindow(),getWindow().getDecorView()).setAppearanceLightStatusBars(!dark);
        WindowCompat.getInsetsController(getWindow(),getWindow().getDecorView()).setAppearanceLightNavigationBars(!dark);
        LinearLayout root=column();
        root.setBackgroundColor(MaterialColors.getColor(root,com.google.android.material.R.attr.colorSurface));
        ViewCompat.setOnApplyWindowInsetsListener(root,(view,insets)->{
            Insets bars=insets.getInsets(WindowInsetsCompat.Type.systemBars()|WindowInsetsCompat.Type.displayCutout());
            view.setPadding(bars.left,bars.top,bars.right,bars.bottom);return insets;
        });
        toolbar=new MaterialToolbar(this);toolbar.setTitle(R.string.studio_title);
        toolbar.getMenu().add(0,1,0,R.string.language).setShowAsAction(android.view.MenuItem.SHOW_AS_ACTION_NEVER);
        toolbar.setOnMenuItemClickListener(item->{if(item.getItemId()==1&&!busy){chooseLanguage();return true;}return false;});
        root.addView(toolbar,new LinearLayout.LayoutParams(-1,dp(64)));
        ScrollView scroll=new ScrollView(this);scroll.setFillViewport(true);
        LinearLayout layout=column();layout.setPadding(dp(16),dp(8),dp(16),dp(24));
        scroll.addView(layout,new ScrollView.LayoutParams(-1,-2));
        root.addView(scroll,new LinearLayout.LayoutParams(-1,0,1));
        MaterialCardView hero=new MaterialCardView(this);hero.setRadius(dp(24));hero.setCardElevation(0);hero.setStrokeWidth(0);
        hero.setCardBackgroundColor(MaterialColors.getColor(hero,com.google.android.material.R.attr.colorPrimaryContainer));
        LinearLayout intro=column();intro.setPadding(dp(22),dp(20),dp(22),dp(20));
        int foreground=MaterialColors.getColor(hero,com.google.android.material.R.attr.colorOnPrimaryContainer);
        MaterialTextView heading=text(R.string.subtitle,com.google.android.material.R.style.TextAppearance_Material3_HeadlineSmall);heading.setTextColor(foreground);
        MaterialTextView description=text(R.string.intro,com.google.android.material.R.style.TextAppearance_Material3_BodyMedium);description.setTextColor(foreground);
        add(intro,heading,0);add(intro,description,8);hero.addView(intro);add(layout,hero,0);
        LinearLayout conn=section(layout,R.string.connection_section,0);
        connection=text(R.string.connection_none,com.google.android.material.R.style.TextAppearance_Material3_BodyMedium);add(conn,connection,6);
        MaterialButton checkConnection=action(R.string.connection_refresh,false);add(conn,checkConnection,8);checkConnection.setOnClickListener(v->refreshConnection());
        LinearLayout source=section(layout,R.string.source_section,R.string.source_hint);
        select=action(R.string.select_files,false);add(source,select,12);
        LinearLayout destination=section(layout,R.string.destination_section,R.string.destination_hint);
        target=action(R.string.select_destination,false);add(destination,target,12);
        LinearLayout quality=section(layout,R.string.quality_section,R.string.quality_hint);
        TextInputLayout input=new TextInputLayout(this);
        input.setBoxBackgroundMode(TextInputLayout.BOX_BACKGROUND_OUTLINE);
        input.setHint(getString(R.string.quality_label));input.setEndIconMode(TextInputLayout.END_ICON_DROPDOWN_MENU);
        mode=new MaterialAutoCompleteTextView(input.getContext());mode.setInputType(0);
        String[] profiles=getResources().getStringArray(R.array.quality_profiles);
        mode.setAdapter(new ArrayAdapter<>(this,android.R.layout.simple_list_item_1,profiles));
        input.addView(mode,new LinearLayout.LayoutParams(-1,-2));
        mode.setText(profiles[selectedMode],false);
        mode.setOnItemClickListener((parent,view,pos,id)->selectedMode=pos);
        add(quality,input,16);
        lossy=new MaterialSwitch(this);lossy.setText(R.string.lossy);
        lossy.setChecked(saved!=null&&saved.getBoolean("lossy"));add(quality,lossy,12);
        add(quality,text(R.string.lossy_hint,com.google.android.material.R.style.TextAppearance_Material3_BodySmall),4);
        LinearLayout listening=section(layout,R.string.preview_section,R.string.preview_hint);
        add(listening,text(R.string.fx_label,com.google.android.material.R.style.TextAppearance_Material3_BodyMedium),10);
        fxMode=new Spinner(this);fxMode.setAdapter(new ArrayAdapter<>(this,android.R.layout.simple_spinner_dropdown_item,getResources().getStringArray(R.array.fx_profiles)));
        add(listening,fxMode,4);
        previewA=action(R.string.preview_original,false);add(listening,previewA,8);
        previewB=action(R.string.preview_encoded,false);add(listening,previewB,4);
        previewStop=action(R.string.preview_stop,false);add(listening,previewStop,4);
        previewStatus=text(R.string.ready,com.google.android.material.R.style.TextAppearance_Material3_BodyMedium);add(listening,previewStatus,6);
        previewA.setOnClickListener(v->preview(false));previewB.setOnClickListener(v->preview(true));
        previewStop.setOnClickListener(v->stopPreview=true);
        LinearLayout state=section(layout,R.string.status_section,0);
        status=text(R.string.ready,com.google.android.material.R.style.TextAppearance_Material3_BodyMedium);status.setTextIsSelectable(true);add(state,status,8);
        progress=new LinearProgressIndicator(this);progress.setVisibility(View.GONE);add(state,progress,12);
        metrics=text(R.string.transfer_wait,com.google.android.material.R.style.TextAppearance_Material3_BodySmall);add(state,metrics,8);
        start=action(R.string.import_music,true);add(layout,start,16);
        section(layout,R.string.update_section,R.string.update_locked);
        setContentView(root);
        select.setOnClickListener(v->{Intent i=new Intent(Intent.ACTION_OPEN_DOCUMENT);i.setType("audio/*");i.addCategory(Intent.CATEGORY_OPENABLE);i.putExtra(Intent.EXTRA_ALLOW_MULTIPLE,true);startActivityForResult(i,1);});
        target.setOnClickListener(v->{Intent i=new Intent(Intent.ACTION_OPEN_DOCUMENT_TREE);i.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION|Intent.FLAG_GRANT_WRITE_URI_PERMISSION);startActivityForResult(i,2);});
        start.setOnClickListener(v->begin());
        refresh();
    }
    private void chooseLanguage(){
        String[] items={getString(R.string.system_language),getString(R.string.english),getString(R.string.chinese)};
        String current=AppCompatDelegate.getApplicationLocales().toLanguageTags();
        int checked=current.startsWith("zh")?2:current.startsWith("en")?1:0;
        new MaterialAlertDialogBuilder(this).setTitle(R.string.language_title)
            .setSingleChoiceItems(items,checked,(dialog,which)->{
                dialog.dismiss();
                AppCompatDelegate.setApplicationLocales(LocaleListCompat.forLanguageTags(which==1?"en":which==2?"zh-CN":""));
            }).setNegativeButton(R.string.dismiss,null).show();
    }
    @Override protected void onSaveInstanceState(Bundle state){
        super.onSaveInstanceState(state);
        state.putParcelableArrayList("files",files);state.putParcelable("tree",tree);
        state.putInt("profile",selectedMode);state.putBoolean("lossy",lossy.isChecked());
    }
    private void refresh(){
        select.setEnabled(!busy);target.setEnabled(!busy);start.setEnabled(!busy&&!files.isEmpty()&&tree!=null);
        previewA.setEnabled(!busy&&!files.isEmpty());previewB.setEnabled(!busy&&!files.isEmpty());
        previewStop.setEnabled(previewing);fxMode.setEnabled(!busy);
        mode.setEnabled(!busy);lossy.setEnabled(!busy);toolbar.getMenu().findItem(1).setEnabled(!busy);
        select.setText(files.isEmpty()?getString(R.string.select_files):getString(R.string.selected_files,files.size()));
        target.setText(tree==null?R.string.select_destination:R.string.destination_selected);
    }
    @Override protected void onActivityResult(int request,int result,Intent data){
        super.onActivityResult(request,result,data);if(result!=RESULT_OK||data==null)return;
        if(request==1){files.clear();if(data.getClipData()!=null){for(int i=0;i<data.getClipData().getItemCount();++i)files.add(data.getClipData().getItemAt(i).getUri());}else if(data.getData()!=null)files.add(data.getData());}
        if(request==2){tree=data.getData();}
        refresh();
    }
    @Override protected void onStart(){
        super.onStart();
        IntentFilter filter=new IntentFilter();filter.addAction(UsbManager.ACTION_USB_DEVICE_ATTACHED);filter.addAction(UsbManager.ACTION_USB_DEVICE_DETACHED);
        if(android.os.Build.VERSION.SDK_INT>=33)registerReceiver(usbChanges,filter,Context.RECEIVER_EXPORTED);
        else registerReceiver(usbChanges,filter);
        refreshConnection();
    }
    @Override protected void onStop(){stopPreview=true;unregisterReceiver(usbChanges);super.onStop();}
    @Override protected void onPause(){stopPreview=true;super.onPause();}
    private void refreshConnection(){
        UsbManager usb=(UsbManager)getSystemService(Context.USB_SERVICE);
        connection.setText(R.string.connection_none);
        if(usb==null)return;
        for(UsbDevice dev:usb.getDeviceList().values()){
            if(dev.getVendorId()!=0x05ac)continue;
            if(dev.getProductId()==0x1233){connection.setText(R.string.connection_dfu);return;}
            if(dev.getProductId()==0x1303){
                connection.setText(getString(R.string.connection_candidate,"05ac","1303"));return;
            }
        }
    }
    private String displayName(Uri uri)throws IOException{
        try(Cursor c=getContentResolver().query(uri,new String[]{OpenableColumns.DISPLAY_NAME},null,null,null)){
            if(c!=null&&c.moveToFirst()&&c.getString(0)!=null)return c.getString(0);
        }throw new IOException(getString(R.string.error_name));
    }
    private static String safe(String s){
        StringBuilder b=new StringBuilder();
        for(int i=0;i<s.length()&&b.length()<180;++i){char c=s.charAt(i);if(c<32||"<>:\"/\\|?*".indexOf(c)>=0)b.append('_');else b.append(c);}
        String v=b.toString().trim();while(v.endsWith("."))v=v.substring(0,v.length()-1);
        return v.isEmpty()||v.equals(".")||v.equals("..")?"Track":v;
    }
    private Uri child(Uri parent,String name)throws IOException{
        Uri children=DocumentsContract.buildChildDocumentsUriUsingTree(tree,DocumentsContract.getDocumentId(parent));
        try(Cursor c=getContentResolver().query(children,new String[]{DocumentsContract.Document.COLUMN_DOCUMENT_ID,DocumentsContract.Document.COLUMN_DISPLAY_NAME},null,null,null)){
            if(c==null)throw new IOException(getString(R.string.error_list));
            while(c.moveToNext())if(name.equalsIgnoreCase(c.getString(1)))return DocumentsContract.buildDocumentUriUsingTree(tree,c.getString(0));
        }return null;
    }
    private Uri musicDir()throws IOException{
        Uri root=DocumentsContract.buildDocumentUriUsingTree(tree,DocumentsContract.getTreeDocumentId(tree));
        Uri existing=child(root,"Music");if(existing!=null)return existing;
        Uri music=DocumentsContract.createDocument(getContentResolver(),root,DocumentsContract.Document.MIME_TYPE_DIR,"Music");
        if(music==null)throw new IOException(getString(R.string.error_dir));return music;
    }
    private void copy(InputStream in,OutputStream out)throws IOException{
        if(in==null||out==null)throw new IOException(getString(R.string.error_stream));
        byte[] buf=new byte[65536];int n;while((n=in.read(buf))!=-1)if(n>0)out.write(buf,0,n);out.flush();
    }
    private static void clean(File f){File[] children=f.listFiles();if(children!=null)for(File c:children)clean(c);f.delete();}
    private static MessageDigest sha256(){
        try{return MessageDigest.getInstance("SHA-256");}catch(NoSuchAlgorithmException e){throw new IllegalStateException(e);}
    }
    private byte[] hash(InputStream in)throws IOException{
        if(in==null)throw new IOException(getString(R.string.error_stream));
        MessageDigest d=sha256();byte[] buf=new byte[65536];int n;
        while((n=in.read(buf))!=-1)if(n>0)d.update(buf,0,n);
        return d.digest();
    }
    private void importOne(Uri source,Uri music,int rate,boolean allow)throws IOException{
        String original=safe(displayName(source));
        int dot=original.lastIndexOf('.');
        String ext=dot>=0?original.substring(dot):"";
        if(!ext.matches("\\.[A-Za-z0-9]{1,8}"))ext=".audio";
        File stage=new File(getCacheDir(),"import-"+UUID.randomUUID());
        if(!stage.mkdir())throw new IOException(getString(R.string.error_cache));
        try{
            File local=new File(stage,"track"+ext);
            try(InputStream in=getContentResolver().openInputStream(source);OutputStream out=new FileOutputStream(local)){copy(in,out);}
            long prepStart=SystemClock.elapsedRealtimeNanos();
            String result=importNative(local.getAbsolutePath(),stage.getAbsolutePath(),rate,allow);
            double preparation=(SystemClock.elapsedRealtimeNanos()-prepStart)/1e9;
            if(result==null||result.startsWith("ERROR:"))throw new IOException(getString(R.string.error_native));
            File produced=new File(new File(stage,"Music"),result);
            if(!produced.isFile())throw new IOException(getString(R.string.error_output));
            String name=original;
            if(result.endsWith(".opus")&&!ext.equalsIgnoreCase(".opus"))name=(dot>=0?original.substring(0,dot):original)+".opus";
            if(child(music,name)!=null)throw new IOException(getString(R.string.error_exists,name));
            String mime="application/octet-stream"; // Keep the requested extension; verify provider name.
            Uri output=DocumentsContract.createDocument(getContentResolver(),music,mime,name);
            if(output==null)throw new IOException(getString(R.string.error_create));
            try{
                if(!name.equals(displayName(output)))throw new IOException(getString(R.string.error_renamed));
                long writeStart=SystemClock.elapsedRealtimeNanos();
                try(InputStream in=new FileInputStream(produced);OutputStream out=getContentResolver().openOutputStream(output,"w")){copy(in,out);}
                double writeSeconds=Math.max(1e-6,(SystemClock.elapsedRealtimeNanos()-writeStart)/1e9);
                long verifyStart=SystemClock.elapsedRealtimeNanos();
                byte[] expected,actual;
                try(InputStream in=new FileInputStream(produced)){expected=hash(in);}
                try(InputStream in=getContentResolver().openInputStream(output)){actual=hash(in);}
                if(!MessageDigest.isEqual(expected,actual))throw new IOException(getString(R.string.error_verify));
                double verify=(SystemClock.elapsedRealtimeNanos()-verifyStart)/1e9;
                String report=getString(R.string.transfer_metrics,local.length(),produced.length(),preparation,produced.length()/1e6/writeSeconds,verify);
                runOnUiThread(()->metrics.setText(report));
            }catch(Exception e){try{DocumentsContract.deleteDocument(getContentResolver(),output);}catch(Exception ignored){}throw new IOException(e.getMessage()==null?getString(R.string.error_write):e.getMessage(),e);}
        }finally{clean(stage);}
    }
    private void preview(boolean encoded){
        if(busy||files.isEmpty())return;
        busy=true;previewing=true;stopPreview=false;refresh();
        Uri source=files.get(0);int rate=RATES[selectedMode],preset=fxMode.getSelectedItemPosition();boolean allow=lossy.isChecked();
        previewStatus.setText(R.string.preview_preparing);
        worker.execute(()->{
            File stage=new File(getCacheDir(),"preview-"+UUID.randomUUID());
            AudioTrack track=null;AudioFocusRequest focus=null;AudioManager manager=(AudioManager)getSystemService(Context.AUDIO_SERVICE);
            int finalState=R.string.preview_finished;
            try{
                if(!stage.mkdir())throw new IOException(getString(R.string.error_cache));
                File local=new File(stage,"track.audio");
                try(InputStream in=getContentResolver().openInputStream(source);OutputStream out=new FileOutputStream(local)){copy(in,out);}
                File selected=local;String detail=getString(R.string.preview_unchanged);
                if(encoded&&!stopPreview){
                    String name=importNative(local.getAbsolutePath(),stage.getAbsolutePath(),rate,allow);
                    if(name==null||name.startsWith("ERROR:"))throw new IOException(getString(R.string.error_native));
                    selected=new File(new File(stage,"Music"),name);
                    if(!selected.isFile())throw new IOException(getString(R.string.error_output));
                    if(name.endsWith(".opus"))detail=getString(R.string.preview_changed,local.length(),selected.length());
                }
                if(stopPreview){finalState=R.string.preview_stopped;return;}
                short[] pcm=previewNative(selected.getAbsolutePath(),preset);
                if(pcm==null||pcm.length==0||pcm.length%2!=0)throw new IOException(getString(R.string.preview_error));
                if(stopPreview){finalState=R.string.preview_stopped;return;}
                AudioAttributes attrs=new AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_MEDIA).setContentType(AudioAttributes.CONTENT_TYPE_MUSIC).build();
                if(manager==null)throw new IOException(getString(R.string.preview_error));
                focus=new AudioFocusRequest.Builder(AudioManager.AUDIOFOCUS_GAIN_TRANSIENT).setAudioAttributes(attrs)
                    .setOnAudioFocusChangeListener(change->{if(change<0)stopPreview=true;}).build();
                if(manager.requestAudioFocus(focus)!=AudioManager.AUDIOFOCUS_REQUEST_GRANTED)throw new IOException(getString(R.string.preview_error));
                int min=AudioTrack.getMinBufferSize(48000,AudioFormat.CHANNEL_OUT_STEREO,AudioFormat.ENCODING_PCM_16BIT);
                if(min<=0)throw new IOException(getString(R.string.preview_error));
                track=new AudioTrack.Builder().setAudioAttributes(attrs).setAudioFormat(new AudioFormat.Builder().setSampleRate(48000).setChannelMask(AudioFormat.CHANNEL_OUT_STEREO).setEncoding(AudioFormat.ENCODING_PCM_16BIT).build()).setBufferSizeInBytes(Math.max(min,8192)).setTransferMode(AudioTrack.MODE_STREAM).build();
                if(track.getState()!=AudioTrack.STATE_INITIALIZED)throw new IOException(getString(R.string.preview_error));
                final String report=detail;runOnUiThread(()->previewStatus.setText(getString(R.string.preview_playing,report)));
                track.play();int at=0;
                while(at<pcm.length&&!stopPreview){
                    int n=track.write(pcm,at,Math.min(2048,pcm.length-at),AudioTrack.WRITE_BLOCKING);
                    if(n<=0)throw new IOException(getString(R.string.preview_error));
                    at+=n;
                }
                long deadline=SystemClock.elapsedRealtime()+2000;
                while(!stopPreview&&Integer.toUnsignedLong(track.getPlaybackHeadPosition())<at/2&&SystemClock.elapsedRealtime()<deadline)SystemClock.sleep(20);
                if(stopPreview)finalState=R.string.preview_stopped;
            }catch(Exception e){finalState=stopPreview?R.string.preview_stopped:R.string.preview_error;}
            finally{
                if(track!=null){try{track.pause();track.flush();}catch(Exception ignored){}track.release();}
                if(focus!=null&&manager!=null)manager.abandonAudioFocusRequest(focus);
                clean(stage);
                final int state=finalState;
                runOnUiThread(()->{busy=false;previewing=false;previewStatus.setText(state);refresh();});
            }
        });
    }
    private void begin(){
        if(busy||files.isEmpty()||tree==null)return;
        busy=true;refresh();
        List<Uri> sources=new ArrayList<>(files);int rate=RATES[selectedMode];boolean allow=lossy.isChecked();
        progress.setVisibility(View.VISIBLE);progress.setMax(sources.size());progress.setProgress(0);
        status.setText(getString(R.string.working,1,sources.size()));
        worker.execute(()->{
            int ok=0;StringBuilder errors=new StringBuilder();
            try{
                Uri music=musicDir();
                for(int i=0;i<sources.size();++i){
                    Uri uri=sources.get(i);final int index=i+1;
                    runOnUiThread(()->status.setText(getString(R.string.working,index,sources.size())));
                    try{importOne(uri,music,rate,allow);++ok;}
                    catch(Exception e){
                        String name;try{name=displayName(uri);}catch(Exception ignored){name=Integer.toString(index);}
                        String detail=e instanceof IOException&&e.getMessage()!=null?e.getMessage():getString(R.string.error_generic);
                        errors.append(getString(R.string.failed_file,name,detail)).append('\n');
                    }
                    runOnUiThread(()->progress.setProgressCompat(index,true));
                }
            }catch(Exception e){errors.append(getString(R.string.error_generic));}
            String message=getString(R.string.done,ok,sources.size())+"\n"+errors;
            runOnUiThread(()->{busy=false;status.setText(message);progress.setVisibility(View.GONE);refresh();});
        });
    }
    @Override public void onBackPressed(){if(busy){Toast.makeText(this,R.string.busy,Toast.LENGTH_SHORT).show();return;}super.onBackPressed();}
    @Override protected void onDestroy(){worker.shutdown();super.onDestroy();}
}
