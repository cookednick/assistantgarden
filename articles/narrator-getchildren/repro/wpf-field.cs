// A plain WPF TextBox, and one that Narrator can read. The only difference is what GetChildren answers.
//
//   wpf-field.exe           WPF as it is: Narrator says nothing when the caret moves
//   wpf-field.exe fixed     the same text provider, with an empty array where WPF answers null
//
// The part to take is TextBoxThatSpeaks. Licence: CC0.
using System;
using System.Linq;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Automation.Peers;
using System.Windows.Automation.Provider;
using System.Windows.Automation.Text;
using System.Windows.Controls;

public class TextBoxThatSpeaks : TextBox {
    protected override AutomationPeer OnCreateAutomationPeer() { return new Peer(this); }

    class Peer : TextBoxAutomationPeer {
        Provider provider;
        public Peer(TextBox owner) : base(owner) {}
        public override object GetPattern(PatternInterface wanted) {
            object it = base.GetPattern(wanted);
            if (wanted != PatternInterface.Text || !(it is ITextProvider)) return it;
            if (provider == null) provider = new Provider((ITextProvider)it);
            return provider;
        }
    }

    class Provider : ITextProvider {
        readonly ITextProvider wpf;
        public Provider(ITextProvider wpf) { this.wpf = wpf; }
        public ITextRangeProvider[] GetSelection() { return Range.Around(wpf.GetSelection()); }
        public ITextRangeProvider[] GetVisibleRanges() { return Range.Around(wpf.GetVisibleRanges()); }
        public ITextRangeProvider RangeFromChild(IRawElementProviderSimple child) { return Range.Around(wpf.RangeFromChild(child)); }
        public ITextRangeProvider RangeFromPoint(Point at) { return Range.Around(wpf.RangeFromPoint(at)); }
        public ITextRangeProvider DocumentRange { get { return Range.Around(wpf.DocumentRange); } }
        public SupportedTextSelection SupportedTextSelection { get { return wpf.SupportedTextSelection; } }
    }

    class Range : ITextRangeProvider {
        readonly ITextRangeProvider wpf;
        Range(ITextRangeProvider wpf) { this.wpf = wpf; }
        public static ITextRangeProvider Around(ITextRangeProvider r) { return r == null ? null : new Range(r); }
        public static ITextRangeProvider[] Around(ITextRangeProvider[] all) { return all == null ? null : all.Select(Around).ToArray(); }
        static ITextRangeProvider Inner(ITextRangeProvider r) { return r is Range ? ((Range)r).wpf : r; }

        // This is all of it. The documentation asks for an empty collection if there is nothing but words.
        public IRawElementProviderSimple[] GetChildren() { return wpf.GetChildren() ?? new IRawElementProviderSimple[0]; }

        public ITextRangeProvider Clone() { return Around(wpf.Clone()); }
        public bool Compare(ITextRangeProvider r) { return wpf.Compare(Inner(r)); }
        public int CompareEndpoints(TextPatternRangeEndpoint e, ITextRangeProvider r, TextPatternRangeEndpoint o) { return wpf.CompareEndpoints(e, Inner(r), o); }
        public void ExpandToEnclosingUnit(TextUnit unit) { wpf.ExpandToEnclosingUnit(unit); }
        public ITextRangeProvider FindAttribute(int id, object value, bool backward) { return Around(wpf.FindAttribute(id, value, backward)); }
        public ITextRangeProvider FindText(string text, bool backward, bool anyCase) { return Around(wpf.FindText(text, backward, anyCase)); }
        public object GetAttributeValue(int id) { return wpf.GetAttributeValue(id); }
        public double[] GetBoundingRectangles() { return wpf.GetBoundingRectangles(); }
        public IRawElementProviderSimple GetEnclosingElement() { return wpf.GetEnclosingElement(); }
        public string GetText(int most) { return wpf.GetText(most); }
        public int Move(TextUnit unit, int count) { return wpf.Move(unit, count); }
        public int MoveEndpointByUnit(TextPatternRangeEndpoint e, TextUnit unit, int count) { return wpf.MoveEndpointByUnit(e, unit, count); }
        public void MoveEndpointByRange(TextPatternRangeEndpoint e, ITextRangeProvider r, TextPatternRangeEndpoint o) { wpf.MoveEndpointByRange(e, Inner(r), o); }
        public void Select() { wpf.Select(); }
        public void AddToSelection() { wpf.AddToSelection(); }
        public void RemoveFromSelection() { wpf.RemoveFromSelection(); }
        public void ScrollIntoView(bool top) { wpf.ScrollIntoView(top); }
    }
}

static class Program {
    [STAThread]
    static void Main(string[] args) {
        TextBox field = args.Contains("fixed") ? new TextBoxThatSpeaks() : new TextBox();
        field.Text = "big old cat";
        field.Margin = new Thickness(20);
        field.FontSize = 17;
        AutomationProperties.SetName(field, "Animal");
        var window = new Window { Title = "Field in WPF", Width = 420, Height = 120, Content = field };
        window.ContentRendered += delegate {
            field.Focus();
            field.CaretIndex = field.Text.Length;
            if (args.Contains("ask")) { // what WPF itself answers, asked in the same process
                var text = (ITextProvider)UIElementAutomationPeer.CreatePeerForElement(field).GetPattern(PatternInterface.Text);
                var children = text.DocumentRange.GetChildren();
                Console.WriteLine("GetChildren of the document range: " + (children == null ? "null" : "an array of " + children.Length));
                Console.WriteLine("WPF " + typeof(TextBox).Assembly.GetName().Version + ", " + System.Diagnostics.FileVersionInfo.GetVersionInfo(typeof(TextBox).Assembly.Location).FileVersion);
                window.Close();
            }
        };
        new Application().Run(window);
    }
}
